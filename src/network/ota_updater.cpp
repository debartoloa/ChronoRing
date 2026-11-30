#include "ota_updater.h"
#include "network_manager.h"
#include "../hardware_pins.h"
#include "../relay_controller.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Update.h>

GitHubOtaStatus OtaUpdater::_status = {};
SemaphoreHandle_t OtaUpdater::_mutex = nullptr;
volatile bool OtaUpdater::_taskRunning = false;
volatile uint8_t OtaUpdater::_pendingAction = 0;

constexpr const char* OtaUpdater::MANIFEST_HOST;
constexpr const char* OtaUpdater::MANIFEST_URL;

void OtaUpdater::begin() {
    if (_mutex == nullptr) {
        _mutex = xSemaphoreCreateMutex();
    }
    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        memset(&_status, 0, sizeof(_status));
        _status.state = GitHubOtaState::IDLE;
        xSemaphoreGive(_mutex);
    }
}

const char* OtaUpdater::stateToString(GitHubOtaState state) {
    switch (state) {
        case GitHubOtaState::CHECKING:    return "checking";
        case GitHubOtaState::AVAILABLE:   return "available";
        case GitHubOtaState::UP_TO_DATE:  return "up_to_date";
        case GitHubOtaState::DOWNLOADING: return "downloading";
        case GitHubOtaState::FLASHING:    return "flashing";
        case GitHubOtaState::SUCCESS:     return "success";
        case GitHubOtaState::ERROR:       return "error";
        default:                          return "idle";
    }
}

GitHubOtaStatus OtaUpdater::getStatus() {
    if (_mutex == nullptr) {
        begin();
    }
    GitHubOtaStatus copy = {};
    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        copy = _status;
        xSemaphoreGive(_mutex);
    }
    return copy;
}

void OtaUpdater::setErrorState(const char* msg) {
    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        _status.state = GitHubOtaState::ERROR;
        strlcpy(_status.errorMsg, msg ? msg : "Errore OTA GitHub", sizeof(_status.errorMsg));
        xSemaphoreGive(_mutex);
    }
    Serial.printf("[OTA-GH] ERRORE: %s\n", msg ? msg : "");
}

int OtaUpdater::compareSemVer(const char* a, const char* b) {
    int aMaj = 0, aMin = 0, aPat = 0;
    int bMaj = 0, bMin = 0, bPat = 0;
    if (a && (*a == 'v' || *a == 'V')) ++a;
    if (b && (*b == 'v' || *b == 'V')) ++b;
    if (a) sscanf(a, "%d.%d.%d", &aMaj, &aMin, &aPat);
    if (b) sscanf(b, "%d.%d.%d", &bMaj, &bMin, &bPat);

    if (aMaj != bMaj) return (aMaj > bMaj) ? 1 : -1;
    if (aMin != bMin) return (aMin > bMin) ? 1 : -1;
    if (aPat != bPat) return (aPat > bPat) ? 1 : -1;
    return 0;
}

bool OtaUpdater::requestCheck() {
    if (_mutex == nullptr) begin();
    if (_taskRunning) return false;

    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        _status.state = GitHubOtaState::CHECKING;
        _status.errorMsg[0] = '\0';
        _status.progressPct = 0;
        xSemaphoreGive(_mutex);
    }
    _pendingAction = 1;
    _taskRunning = true;

    BaseType_t res = xTaskCreatePinnedToCore(
        OtaUpdater::otaTask, "ChronoGhOta", 10240, nullptr, 1, nullptr, CHRONO_NET_CORE
    );
    if (res != pdPASS) {
        _taskRunning = false;
        setErrorState("Memoria insufficiente per avviare verifica OTA.");
        return false;
    }
    return true;
}

bool OtaUpdater::requestInstall() {
    if (_mutex == nullptr) begin();
    if (_taskRunning) return false;

    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        _status.state = GitHubOtaState::DOWNLOADING;
        _status.errorMsg[0] = '\0';
        _status.bytesWritten = 0;
        _status.totalBytes = 0;
        _status.progressPct = 0;
        xSemaphoreGive(_mutex);
    }
    _pendingAction = 2;
    _taskRunning = true;

    BaseType_t res = xTaskCreatePinnedToCore(
        OtaUpdater::otaTask, "ChronoGhOta", 10240, nullptr, 1, nullptr, CHRONO_NET_CORE
    );
    if (res != pdPASS) {
        _taskRunning = false;
        setErrorState("Memoria insufficiente per avviare download OTA.");
        return false;
    }
    return true;
}

void OtaUpdater::otaTask(void* pvParameters) {
    (void)pvParameters;
    uint8_t action = _pendingAction;
    if (action == 1) {
        checkManifestInternal();
    } else if (action == 2) {
        if (checkManifestInternal()) {
            GitHubOtaStatus st = getStatus();
            if (st.state == GitHubOtaState::AVAILABLE || strlen(st.downloadUrl) > 0) {
                downloadAndFlashInternal();
            }
        }
    }
    _taskRunning = false;
    vTaskDelete(nullptr);
}

bool OtaUpdater::checkManifestInternal() {
    if (!NetworkManager::isStaConnected()) {
        setErrorState("Wi-Fi STA non connesso: impossibile contattare GitHub.");
        return false;
    }

    IPAddress hostIp;
    if (WiFi.hostByName(MANIFEST_HOST, hostIp) != 1 || hostIp == IPAddress((uint32_t)0)) {
        setErrorState("DNS/Internet non raggiungibile (raw.githubusercontent.com).");
        return false;
    }

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.setConnectTimeout(10000);
    http.setTimeout(10000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    if (!http.begin(client, MANIFEST_URL)) {
        http.end();
        client.stop();
        setErrorState("Inizializzazione HTTPS verso GitHub fallita.");
        return false;
    }

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        char errBuf[96];
        snprintf(errBuf, sizeof(errBuf), "Errore HTTP %d durante lettura manifest.json", code);
        http.end();
        client.stop();
        setErrorState(errBuf);
        return false;
    }

    String payload = http.getString();
    http.end();
    client.stop();

    JsonDocument doc;
    DeserializationError jErr = deserializeJson(doc, payload);
    if (jErr || !doc.is<JsonObject>()) {
        setErrorState("manifest.json malformato o non valido.");
        return false;
    }

    const char* remoteVer = doc["version"] | "";
    const char* notes = doc["release_notes"] | "";
    JsonObject targetObj = doc["targets"][FW_TARGET_ID].as<JsonObject>();
    if (strlen(remoteVer) == 0 || targetObj.isNull()) {
        char errBuf[112];
        snprintf(errBuf, sizeof(errBuf), "Target '%s' non trovato in manifest.json.", FW_TARGET_ID);
        setErrorState(errBuf);
        return false;
    }

    const char* dlUrl = targetObj["url"] | "";
    uint32_t remSize = targetObj["size"] | 0U;
    if (strlen(dlUrl) == 0) {
        setErrorState("URL binario mancante nel manifest per questo target.");
        return false;
    }

    int cmp = compareSemVer(remoteVer, FW_VERSION);
    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        strlcpy(_status.remoteVersion, remoteVer, sizeof(_status.remoteVersion));
        strlcpy(_status.releaseNotes, notes, sizeof(_status.releaseNotes));
        strlcpy(_status.downloadUrl, dlUrl, sizeof(_status.downloadUrl));
        _status.remoteSize = remSize;
        _status.errorMsg[0] = '\0';
        _status.state = (cmp > 0) ? GitHubOtaState::AVAILABLE : GitHubOtaState::UP_TO_DATE;
        xSemaphoreGive(_mutex);
    }

    Serial.printf("[OTA-GH] Manifest OK: locale=v%s | remoto=v%s | target=%s (%u B)\n",
                  FW_VERSION, remoteVer, FW_TARGET_ID, (unsigned)remSize);
    return true;
}

bool OtaUpdater::downloadAndFlashInternal() {
    GitHubOtaStatus st = getStatus();
    if (strlen(st.downloadUrl) == 0) {
        setErrorState("Nessun URL valido per questo target hardware.");
        return false;
    }

    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        _status.state = GitHubOtaState::DOWNLOADING;
        _status.bytesWritten = 0;
        _status.progressPct = 0;
        xSemaphoreGive(_mutex);
    }

    WiFiClientSecure client;
    client.setInsecure();

    HTTPClient http;
    http.setConnectTimeout(12000);
    http.setTimeout(15000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

    Serial.printf("[OTA-GH] Download binario target '%s': %s\n", FW_TARGET_ID, st.downloadUrl);
    if (!http.begin(client, st.downloadUrl)) {
        http.end();
        client.stop();
        setErrorState("Connessione HTTPS al binario GitHub fallita.");
        return false;
    }

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        char errBuf[96];
        snprintf(errBuf, sizeof(errBuf), "Errore HTTP %d durante download binario.", code);
        http.end();
        client.stop();
        setErrorState(errBuf);
        return false;
    }

    int contentLen = http.getSize();
    uint32_t expectedLen = (contentLen > 0) ? static_cast<uint32_t>(contentLen) : st.remoteSize;

    // Sicurezza Hardware: porta il relè in stato di riposo prima di scrivere in Flash
    RelayController::forceOff();

    if (!Update.begin((expectedLen > 0) ? expectedLen : UPDATE_SIZE_UNKNOWN, U_FLASH)) {
        String uErr = Update.errorString();
        http.end();
        client.stop();
        char errBuf[112];
        snprintf(errBuf, sizeof(errBuf), "Update.begin fallito: %s", uErr.c_str());
        setErrorState(errBuf);
        return false;
    }

    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        _status.state = GitHubOtaState::FLASHING;
        _status.totalBytes = expectedLen;
        xSemaphoreGive(_mutex);
    }

    WiFiClient* stream = http.getStreamPtr();
    uint8_t buf[2048];
    uint32_t writtenTotal = 0;
    uint32_t lastDataMs = millis();

    while (http.connected() && (expectedLen == 0 || writtenTotal < expectedLen)) {
        size_t avail = stream->available();
        if (avail > 0) {
            size_t toRead = (avail > sizeof(buf)) ? sizeof(buf) : avail;
            int readBytes = stream->readBytes(buf, toRead);
            if (readBytes > 0) {
                size_t w = Update.write(buf, static_cast<size_t>(readBytes));
                if (w != static_cast<size_t>(readBytes)) {
                    String uErr = Update.errorString();
                    Update.abort();
                    http.end();
                    client.stop();
                    char errBuf[112];
                    snprintf(errBuf, sizeof(errBuf), "Errore scrittura Flash: %s", uErr.c_str());
                    setErrorState(errBuf);
                    return false;
                }
                writtenTotal += static_cast<uint32_t>(w);
                lastDataMs = millis();

                if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(5)) == pdTRUE) {
                    _status.bytesWritten = writtenTotal;
                    if (expectedLen > 0) {
                        uint32_t pct = (writtenTotal * 100UL) / expectedLen;
                        _status.progressPct = (pct > 100UL) ? 100 : static_cast<uint8_t>(pct);
                    }
                    xSemaphoreGive(_mutex);
                }
            }
        } else {
            if (millis() - lastDataMs > 15000UL) {
                Update.abort();
                http.end();
                client.stop();
                setErrorState("Timeout ricezione stream binario da GitHub.");
                return false;
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }

    http.end();
    client.stop();

    if (expectedLen > 0 && writtenTotal != expectedLen) {
        Update.abort();
        char errBuf[96];
        snprintf(errBuf, sizeof(errBuf), "Download incompleto (%u/%u B).",
                 (unsigned)writtenTotal, (unsigned)expectedLen);
        setErrorState(errBuf);
        return false;
    }

    if (!Update.end(true)) {
        String uErr = Update.errorString();
        char errBuf[112];
        snprintf(errBuf, sizeof(errBuf), "Verifica finale OTA fallita: %s", uErr.c_str());
        setErrorState(errBuf);
        return false;
    }

    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        _status.state = GitHubOtaState::SUCCESS;
        _status.progressPct = 100;
        _status.bytesWritten = writtenTotal;
        xSemaphoreGive(_mutex);
    }

    Serial.printf("[OTA-GH] Aggiornamento completato (%u B)! Riavvio tra 2 secondi...\n", (unsigned)writtenTotal);
    vTaskDelay(pdMS_TO_TICKS(2000));
    ESP.restart();
    return true;
}
