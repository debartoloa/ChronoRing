#include "scheduler.h"
#include "../hardware_pins.h"
#include "../config_manager.h"
#include "../relay_controller.h"
#include "../audio/audio_manager.h"
#include "../network/network_manager.h"

TaskHandle_t Scheduler::_schedulerTaskHandle = nullptr;
int Scheduler::_lastTriggeredYday = -1;
int Scheduler::_lastTriggeredHour = -1;
int Scheduler::_lastTriggeredMin  = -1;
char Scheduler::_lastTriggeredStr[48] = "Nessuno";

void Scheduler::begin() {
    if (_schedulerTaskHandle == nullptr) {
        xTaskCreatePinnedToCore(
            Scheduler::schedulerTask,
            "ChronoSchedTask",
            4096,
            nullptr,
            2, // Priorità superiore rispetto ai task di background
            &_schedulerTaskHandle,
            CHRONO_APP_CORE
        );
        Serial.printf("[SCHEDULER] Task Scheduler settimanale avviato su Core %d (frequenza: 1 Hz).\n", CHRONO_APP_CORE);
    }
}

void Scheduler::schedulerTask(void* pvParameters) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    for (;;) {
        checkAndTriggerBell();
        vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(1000));
    }
}

void Scheduler::checkAndTriggerBell() {
    struct tm timeinfo;
    if (!NetworkManager::getCurrentLocalTime(timeinfo)) {
        return;
    }

    // 1. Verifica indice giorno valido (0 = Dom .. 6 = Sab); il filtro sui giorni attivi
    // viene gestito per ogni singola campanella tramite item.daysMask.
    int wday = timeinfo.tm_wday;
    if (wday < 0 || wday > 6) {
        return;
    }

    SystemConfig cfg = ConfigManager::getConfig();

    // 2. Verifica sospensione globale
    if (cfg.suspended) {
        return;
    }

    // 3. Evita doppi scatti nello stesso minuto dello stesso giorno dell'anno
    if (timeinfo.tm_yday == _lastTriggeredYday &&
        timeinfo.tm_hour == _lastTriggeredHour &&
        timeinfo.tm_min  == _lastTriggeredMin) {
        return;
    }

    if (timeinfo.tm_sec > 15) {
        return;
    }

    uint8_t todayBit = (1 << wday);

    // 4. Scansione degli orari programmati in config.json
    for (const auto& item : cfg.schedule) {
        if (!item.enabled) {
            continue;
        }

        if ((item.daysMask & todayBit) == 0) {
            continue;
        }

        if (item.hour == static_cast<uint8_t>(timeinfo.tm_hour) &&
            item.minute == static_cast<uint8_t>(timeinfo.tm_min)) {

            const char* lbl = (strlen(item.label) > 0) ? item.label : "Campanella";
            _lastTriggeredYday = timeinfo.tm_yday;
            _lastTriggeredHour = timeinfo.tm_hour;
            _lastTriggeredMin  = timeinfo.tm_min;
            snprintf(_lastTriggeredStr, sizeof(_lastTriggeredStr), "%02d:%02d (%s)",
                     timeinfo.tm_hour, timeinfo.tm_min, lbl);

            Serial.printf("[SCHEDULER] >>> SQUILLO AUTOMATICO '%s' DELLE %02d:%02d (Profilo=%u, Durata=%u ms) <<<\n",
                          lbl, timeinfo.tm_hour, timeinfo.tm_min, item.audioProfile, cfg.relayPulseMs);

            if (item.audioProfile == 0) {
                RelayController::trigger(cfg.relayPulseMs);
            } else {
                AudioManager::play(static_cast<AudioProfile>(item.audioProfile), false);
            }
            break;
        }
    }
}

bool Scheduler::getNextBellDetails(String& eventLabel, String& countdownStr) {
    SystemConfig cfg = ConfigManager::getConfig();
    if (cfg.suspended) {
        eventLabel = "SUONI AUTOMATICI SOSPESI";
        countdownStr = "";
        return false;
    }

    struct tm timeinfo;
    if (!NetworkManager::getCurrentLocalTime(timeinfo)) {
        eventLabel = "Attesa NTP...";
        countdownStr = "--m --s";
        return false;
    }

    int wday = timeinfo.tm_wday;
    if (wday < 0 || wday > 6) {
        eventLabel = "Orario non valido";
        countdownStr = "--m --s";
        return false;
    }

    uint8_t todayBit = (1 << wday);
    int currentSecOfDay = timeinfo.tm_hour * 3600 + timeinfo.tm_min * 60 + timeinfo.tm_sec;
    int bestSecOfDay = 24 * 3600 + 1;
    uint8_t bestH = 0, bestM = 0;
    char bestLabel[32] = "Campanella";
    bool anyEnabledToday = false;

    for (const auto& item : cfg.schedule) {
        if (!item.enabled) continue;
        if ((item.daysMask & todayBit) == 0) continue;

        anyEnabledToday = true;
        int itemSecOfDay = item.hour * 3600 + item.minute * 60;
        if (itemSecOfDay > currentSecOfDay && itemSecOfDay < bestSecOfDay) {
            bestSecOfDay = itemSecOfDay;
            bestH = item.hour;
            bestM = item.minute;
            const char* lbl = (strlen(item.label) > 0) ? item.label : "Campanella";
            strlcpy(bestLabel, lbl, sizeof(bestLabel));
        }
    }

    if (bestSecOfDay <= 24 * 3600) {
        char labelBuf[48];
        snprintf(labelBuf, sizeof(labelBuf), "%s %02u:%02u",
                 bestLabel, bestH, bestM);
        eventLabel = String(labelBuf);

        int diffSec = bestSecOfDay - currentSecOfDay;
        int remH = diffSec / 3600;
        int remM = (diffSec % 3600) / 60;
        int remS = diffSec % 60;

        char cdBuf[24];
        if (remH > 0) {
            snprintf(cdBuf, sizeof(cdBuf), "-%dh %02dm %02ds", remH, remM, remS);
        } else {
            snprintf(cdBuf, sizeof(cdBuf), "-%02dm %02ds", remM, remS);
        }
        countdownStr = String(cdBuf);
        return true;
    }

    if (!anyEnabledToday) {
        eventLabel = (wday == 0) ? "Domenica" : "Nessun suono oggi";
        countdownStr = "Riposo";
    } else {
        eventLabel = "Fine lezioni oggi";
        countdownStr = "A domani";
    }
    return false;
}

String Scheduler::getNextBellString() {
    String label, cd;
    if (getNextBellDetails(label, cd)) {
        return label + " (" + cd + ")";
    }
    return label;
}

String Scheduler::getLastTriggeredString() {
    return String(_lastTriggeredStr);
}
