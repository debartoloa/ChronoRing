#include "audio_manager.h"
#include "embedded_audio.h"
#include "../hardware_pins.h"
#include "../config_manager.h"
#include "../relay_controller.h"
#include <LittleFS.h>

#if (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_I2S)
    #include <driver/i2s.h>
    #if AUDIO_ES8311_ENABLED
        #include <Wire.h>
    #endif
#endif

AudioStatus AudioManager::_status = {};
SemaphoreHandle_t AudioManager::_mutex = nullptr;
TaskHandle_t AudioManager::_audioTaskHandle = nullptr;
volatile bool AudioManager::_stopRequested = false;
volatile bool AudioManager::_playPending = false;
volatile AudioProfile AudioManager::_pendingProfile = AudioProfile::BELL_STANDARD;
volatile bool AudioManager::_pendingLoop = false;
bool AudioManager::_hwInitialized = false;

constexpr uint32_t AudioManager::RELAY_PRE_ROLL_MS;
constexpr uint32_t AudioManager::RELAY_POST_ROLL_MS;

const char* AudioManager::profileToName(AudioProfile p) {
    switch (p) {
        case AudioProfile::RELAY_ONLY:             return "Solo Relè (Tradizionale)";
        case AudioProfile::BELL_STANDARD:          return "Campanella 1 (Normale)";
        case AudioProfile::BELL_ALT:               return "Campanella 2 (Alternativa)";
        case AudioProfile::BELL_3_RINGS_EMERGENCY: return "Allarme 3 Squilli (3x)";
        case AudioProfile::VOICE_EVACUATE:         return "Allarme: Evacuare l'Istituto";
        default:                                   return "Campanella 1 (Normale)";
    }
}

const char* AudioManager::profileToPath(AudioProfile p) {
    switch (p) {
        case AudioProfile::BELL_STANDARD:          return "/audio/bell_standard.wav";
        case AudioProfile::BELL_ALT:               return "/audio/bell_alt.wav";
        case AudioProfile::BELL_3_RINGS_EMERGENCY: return "/audio/bell_standard.wav";
        case AudioProfile::VOICE_EVACUATE:         return "/audio/voice_evacuate.wav";
        default:                                   return "";
    }
}

uint8_t AudioManager::profileToDfTrack(AudioProfile p) {
    switch (p) {
        case AudioProfile::BELL_STANDARD:          return 1;
        case AudioProfile::BELL_ALT:               return 2;
        case AudioProfile::BELL_3_RINGS_EMERGENCY: return 1;
        case AudioProfile::VOICE_EVACUATE:         return 3;
        default:                                   return 0;
    }
}

const char* AudioManager::stateToString(AudioState s) {
    switch (s) {
        case AudioState::PLAYING:  return "playing";
        case AudioState::STOPPING: return "stopping";
        case AudioState::ERROR:    return "error";
        default:                   return "idle";
    }
}

bool AudioManager::fileExists(AudioProfile p) {
    const char* path = profileToPath(p);
    if (path && strlen(path) > 0 && LittleFS.exists(path)) return true;
    const uint8_t* d = nullptr;
    size_t l = 0;
    return getEmbeddedWav(p, d, l);
}

bool AudioManager::getEmbeddedWav(AudioProfile p, const uint8_t*& outData, size_t& outLen) {
    switch (p) {
        case AudioProfile::BELL_STANDARD:
        case AudioProfile::BELL_3_RINGS_EMERGENCY:
            outData = EMBEDDED_BELL_STANDARD_WAV;
            outLen  = EMBEDDED_BELL_STANDARD_WAV_LEN;
            return true;
        case AudioProfile::BELL_ALT:
            outData = EMBEDDED_BELL_ALT_WAV;
            outLen  = EMBEDDED_BELL_ALT_WAV_LEN;
            return true;
        case AudioProfile::VOICE_EVACUATE:
            outData = EMBEDDED_VOICE_EVACUATE_WAV;
            outLen  = EMBEDDED_VOICE_EVACUATE_WAV_LEN;
            return true;
        default:
            outData = nullptr;
            outLen  = 0;
            return false;
    }
}

#if (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_I2S) && AUDIO_ES8311_ENABLED
static bool es8311WriteReg(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(AUDIO_ES8311_I2C_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static bool es8311InitCodec() {
    Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL, 100000);
    Wire.beginTransmission(AUDIO_ES8311_I2C_ADDR);
    if (Wire.endTransmission() != 0) {
        Serial.println("[AUDIO] ES8311 non rilevato su I2C 0x18 (uso I2S standard).");
        return false;
    }

    // Sequenza minima avvio DAC ES8311 per riproduzione I2S 16-bit
    es8311WriteReg(0x00, 0x1F); // Reset soft
    delay(5);
    es8311WriteReg(0x00, 0x80); // Power ON
    es8311WriteReg(0x01, 0x3F); // Enable clocks
    es8311WriteReg(0x02, 0x00); // MCLK from pad
    es8311WriteReg(0x03, 0x10);
    es8311WriteReg(0x04, 0x10);
    es8311WriteReg(0x05, 0x00);
    es8311WriteReg(0x06, 0x03);
    es8311WriteReg(0x07, 0x00);
    es8311WriteReg(0x08, 0xFF);
    es8311WriteReg(0x09, 0x0C); // DAC I2S 16-bit
    es8311WriteReg(0x0D, 0x01); // Power up analog/DAC
    es8311WriteReg(0x0E, 0x02);
    es8311WriteReg(0x12, 0x00); // Enable DAC output
    es8311WriteReg(0x13, 0x10);
    es8311WriteReg(0x31, 0x00); // Unmute DAC
    es8311WriteReg(0x32, 0xBF); // DAC Volume
    es8311WriteReg(0x37, 0x08);
    Serial.println("[AUDIO] Codec ES8311 (0x18) inizializzato per output PA.");
    return true;
}
#endif

#if (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_DFPLAYER)
static void sendDfCommand(uint8_t cmd, uint16_t param) {
    uint8_t frame[10] = {
        0x7E, 0xFF, 0x06, cmd, 0x00,
        static_cast<uint8_t>((param >> 8) & 0xFF),
        static_cast<uint8_t>(param & 0xFF),
        0x00, 0x00, 0xEF
    };
    uint16_t sum = 0;
    for (int i = 1; i < 7; ++i) {
        sum += frame[i];
    }
    uint16_t cksum = static_cast<uint16_t>(0xFFFF - sum + 1);
    frame[7] = static_cast<uint8_t>((cksum >> 8) & 0xFF);
    frame[8] = static_cast<uint8_t>(cksum & 0xFF);
    Serial1.write(frame, sizeof(frame));
}
#endif

void AudioManager::setAmpEnabled(bool enabled) {
#if (PIN_AUDIO_AMP_EN >= 0)
    pinMode(PIN_AUDIO_AMP_EN, OUTPUT);
    // NS4150B su Freenove S3 è Active LOW (LOW = Abilitato, HIGH = Muto)
    digitalWrite(PIN_AUDIO_AMP_EN, enabled ? LOW : HIGH);
#else
    (void)enabled;
#endif
}

bool AudioManager::initHardwareBackend() {
    if (_hwInitialized) return true;
    setAmpEnabled(false);

#if (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_I2S)
    i2s_config_t cfg = {};
    #if AUDIO_I2S_USE_INTERNAL_DAC
        cfg.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX | I2S_MODE_DAC_BUILT_IN);
        cfg.sample_rate = 8000;
        cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
        cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
        cfg.communication_format = I2S_COMM_FORMAT_STAND_MSB;
        cfg.intr_alloc_flags = 0;
        cfg.dma_buf_count = 6;
        cfg.dma_buf_len = 256;
        cfg.use_apll = false;
        if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) {
            return false;
        }
        i2s_set_pin(I2S_NUM_0, nullptr);
        i2s_set_dac_mode(I2S_DAC_CHANNEL_RIGHT_EN); // GPIO 25
    #else
        cfg.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
        cfg.sample_rate = 8000;
        cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
        cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
        cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
        cfg.intr_alloc_flags = 0;
        cfg.dma_buf_count = 6;
        cfg.dma_buf_len = 256;
        cfg.use_apll = false;
        cfg.tx_desc_auto_clear = true;
        if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) {
            return false;
        }
        i2s_pin_config_t pins = {};
        pins.mck_io_num   = PIN_I2S_MCK;
        pins.bck_io_num   = PIN_I2S_BCK;
        pins.ws_io_num    = PIN_I2S_WS;
        pins.data_out_num = PIN_I2S_DOUT;
        pins.data_in_num  = I2S_PIN_NO_CHANGE;
        i2s_set_pin(I2S_NUM_0, &pins);
        #if AUDIO_ES8311_ENABLED
            es8311InitCodec();
        #endif
    #endif
    _hwInitialized = true;
    return true;
#elif (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_DFPLAYER)
    Serial1.begin(9600, SERIAL_8N1, PIN_DFPLAYER_RX, PIN_DFPLAYER_TX);
    _hwInitialized = true;
    return true;
#else
    return false;
#endif
}

void AudioManager::begin() {
    if (_mutex == nullptr) {
        _mutex = xSemaphoreCreateMutex();
    }

    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        memset(&_status, 0, sizeof(_status));
        _status.state = AudioState::IDLE;
        _status.activeProfile = AudioProfile::RELAY_ONLY;
        strlcpy(_status.profileName, "Inattivo", sizeof(_status.profileName));
    #if (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_I2S)
        #if AUDIO_I2S_USE_INTERNAL_DAC
            strlcpy(_status.backendName, "DAC Interno GPIO25", sizeof(_status.backendName));
        #elif AUDIO_ES8311_ENABLED
            strlcpy(_status.backendName, "I2S ES8311 (S3)", sizeof(_status.backendName));
        #else
            strlcpy(_status.backendName, "I2S Output", sizeof(_status.backendName));
        #endif
    #elif (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_DFPLAYER)
        strlcpy(_status.backendName, "DFPlayer Mini UART", sizeof(_status.backendName));
    #else
        strlcpy(_status.backendName, "Solo Relè", sizeof(_status.backendName));
    #endif
        xSemaphoreGive(_mutex);
    }

    setAmpEnabled(false);

    // Rimuove eventuali file audio obsoleti su LittleFS senza consumare spazio al boot:
    // i 3 file di default vengono letti direttamente da PROGMEM salvo override su LittleFS.
    if (LittleFS.exists("/audio/bell_3_rings.wav")) LittleFS.remove("/audio/bell_3_rings.wav");
    if (LittleFS.exists("/audio/siren_emergency.wav")) LittleFS.remove("/audio/siren_emergency.wav");

    if (_audioTaskHandle == nullptr) {
        xTaskCreatePinnedToCore(
            AudioManager::audioTask,
            "ChronoAudioTask",
            4096,
            nullptr,
            2,
            &_audioTaskHandle,
            CHRONO_APP_CORE
        );
    }
    Serial.printf("[AUDIO] AudioManager avviato (Backend: %s)\n", _status.backendName);
}

void AudioManager::setError(const char* msg) {
    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        _status.state = AudioState::ERROR;
        _status.isLooping = false;
        strlcpy(_status.errorMsg, msg ? msg : "Errore audio", sizeof(_status.errorMsg));
        xSemaphoreGive(_mutex);
    }
    Serial.printf("[AUDIO] ERRORE: %s\n", msg ? msg : "");
}

AudioStatus AudioManager::getStatus() {
    if (_mutex == nullptr) begin();
    AudioStatus copy = {};
    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        copy = _status;
        xSemaphoreGive(_mutex);
    }
    return copy;
}

bool AudioManager::isPlaying() {
    AudioStatus st = getStatus();
    return (st.state == AudioState::PLAYING || st.state == AudioState::STOPPING);
}

bool AudioManager::play(AudioProfile profile, bool loop) {
    if (profile == AudioProfile::RELAY_ONLY) {
        RelayController::trigger(ConfigManager::getRelayPulseMs());
        return true;
    }

    if (_mutex == nullptr) begin();

    if (isPlaying()) {
        stop();
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    _stopRequested = false;
    _pendingProfile = profile;
    _pendingLoop = loop;
    _playPending = true;

    if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
        _status.state = AudioState::PLAYING;
        _status.activeProfile = profile;
        strlcpy(_status.profileName, profileToName(profile), sizeof(_status.profileName));
        _status.isLooping = loop;
        _status.errorMsg[0] = '\0';
        xSemaphoreGive(_mutex);
    }
    return true;
}

void AudioManager::stop() {
    _playPending = false;
    _stopRequested = true;
    if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        if (_status.state == AudioState::PLAYING) {
            _status.state = AudioState::STOPPING;
        }
        _status.isLooping = false;
        xSemaphoreGive(_mutex);
    }
#if (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_DFPLAYER)
    if (_hwInitialized) {
        sendDfCommand(0x16, 0);
    }
#endif
}

struct WavInfo {
    uint32_t sampleRate;
    uint16_t channels;
    uint16_t bitsPerSample;
    uint32_t dataOffset;
    uint32_t dataSize;
};

struct WavReader {
    bool useProgmem;
    File file;
    const uint8_t* mem;
    size_t memLen;
    size_t pos;

    size_t readBytes(uint8_t* dst, size_t n) {
        if (!useProgmem) {
            int r = file.read(dst, n);
            return (r > 0) ? static_cast<size_t>(r) : 0;
        }
        if (pos >= memLen) return 0;
        size_t avail = memLen - pos;
        size_t toCopy = (n < avail) ? n : avail;
        memcpy_P(dst, mem + pos, toCopy);
        pos += toCopy;
        return toCopy;
    }

    bool seekTo(size_t offset) {
        if (!useProgmem) return file.seek(offset);
        if (offset > memLen) return false;
        pos = offset;
        return true;
    }

    size_t position() const {
        return useProgmem ? pos : const_cast<File&>(file).position();
    }

    size_t available() const {
        return useProgmem ? (memLen > pos ? memLen - pos : 0) : const_cast<File&>(file).available();
    }
};

static bool parseWavReader(WavReader& r, WavInfo& out) {
    uint8_t hdr[12];
    if (r.readBytes(hdr, 12) != 12) return false;
    if (memcmp(hdr, "RIFF", 4) != 0 || memcmp(hdr + 8, "WAVE", 4) != 0) return false;

    bool gotFmt = false;
    bool gotData = false;
    while (r.available() >= 8) {
        uint8_t ch[8];
        if (r.readBytes(ch, 8) != 8) break;
        uint32_t chunkSize = static_cast<uint32_t>(ch[4]) |
                             (static_cast<uint32_t>(ch[5]) << 8) |
                             (static_cast<uint32_t>(ch[6]) << 16) |
                             (static_cast<uint32_t>(ch[7]) << 24);
        if (memcmp(ch, "fmt ", 4) == 0 && chunkSize >= 16) {
            uint8_t fmt[16];
            if (r.readBytes(fmt, 16) != 16) return false;
            uint16_t audioFmt = static_cast<uint16_t>(fmt[0]) | (static_cast<uint16_t>(fmt[1]) << 8);
            if (audioFmt != 1) return false; // Solo PCM
            out.channels = static_cast<uint16_t>(fmt[2]) | (static_cast<uint16_t>(fmt[3]) << 8);
            out.sampleRate = static_cast<uint32_t>(fmt[4]) |
                             (static_cast<uint32_t>(fmt[5]) << 8) |
                             (static_cast<uint32_t>(fmt[6]) << 16) |
                             (static_cast<uint32_t>(fmt[7]) << 24);
            out.bitsPerSample = static_cast<uint16_t>(fmt[14]) | (static_cast<uint16_t>(fmt[15]) << 8);
            if (chunkSize > 16) {
                r.seekTo(r.position() + (chunkSize - 16));
            }
            gotFmt = true;
        } else if (memcmp(ch, "data", 4) == 0) {
            out.dataOffset = r.position();
            out.dataSize = chunkSize;
            gotData = true;
            break;
        } else {
            r.seekTo(r.position() + chunkSize);
        }
    }
    return gotFmt && gotData && out.bitsPerSample == 16 && (out.channels == 1 || out.channels == 2);
}

bool AudioManager::playWavFromLittleFs(const char* path, bool loop) {
#if (AUDIO_BACKEND_DEFAULT != AUDIO_BACKEND_I2S)
    (void)path;
    (void)loop;
    return false;
#else
    WavReader reader = {};
    if (path && LittleFS.exists(path)) {
        reader.useProgmem = false;
        reader.file = LittleFS.open(path, FILE_READ);
        if (!reader.file) {
            setError("Impossibile aprire il file .wav su LittleFS.");
            return false;
        }
    } else {
        const uint8_t* embData = nullptr;
        size_t embLen = 0;
        if (!getEmbeddedWav(_pendingProfile, embData, embLen)) {
            char err[96];
            snprintf(err, sizeof(err), "File audio mancante: %s", path ? path : "");
            setError(err);
            return false;
        }
        reader.useProgmem = true;
        reader.mem = embData;
        reader.memLen = embLen;
        reader.pos = 0;
    }

    if (!initHardwareBackend()) {
        if (!reader.useProgmem && reader.file) reader.file.close();
        setError("Inizializzazione I2S/DAC hardware fallita.");
        return false;
    }

    WavInfo info = {};
    if (!parseWavReader(reader, info)) {
        if (!reader.useProgmem && reader.file) reader.file.close();
        setError("Formato WAV non valido (richiesto PCM 16-bit).");
        return false;
    }

    i2s_set_sample_rates(I2S_NUM_0, info.sampleRate);
    i2s_zero_dma_buffer(I2S_NUM_0);
    setAmpEnabled(true);

    uint8_t volPct = ConfigManager::getConfig().audioVolume;
    if (volPct > 100) volPct = 100;

    int16_t inBuf[128];
    uint16_t outBuf[256]; // Stereo interleaved

    do {
        reader.seekTo(info.dataOffset);
        uint32_t remaining = info.dataSize;

        while (remaining > 0 && !_stopRequested) {
            size_t maxBytes = sizeof(inBuf);
            size_t toRead = (remaining < maxBytes) ? remaining : maxBytes;
            size_t nRead = reader.readBytes(reinterpret_cast<uint8_t*>(inBuf), toRead);
            if (nRead == 0) break;
            remaining -= static_cast<uint32_t>(nRead);

            size_t sampleCount = nRead / 2;
            size_t outIdx = 0;

            if (info.channels == 1) {
                for (size_t i = 0; i < sampleCount; ++i) {
                    int32_t s = (static_cast<int32_t>(inBuf[i]) * volPct) / 100;
                    #if AUDIO_I2S_USE_INTERNAL_DAC
                        uint16_t dac = static_cast<uint16_t>(s + 32768) & 0xFF00;
                        outBuf[outIdx++] = dac;
                        outBuf[outIdx++] = dac;
                    #else
                        uint16_t u = static_cast<uint16_t>(static_cast<int16_t>(s));
                        outBuf[outIdx++] = u;
                        outBuf[outIdx++] = u;
                    #endif
                }
            } else {
                for (size_t i = 0; i + 1 < sampleCount; i += 2) {
                    int32_t sL = (static_cast<int32_t>(inBuf[i]) * volPct) / 100;
                    int32_t sR = (static_cast<int32_t>(inBuf[i + 1]) * volPct) / 100;
                    #if AUDIO_I2S_USE_INTERNAL_DAC
                        uint16_t dac = static_cast<uint16_t>(((sL + sR) / 2) + 32768) & 0xFF00;
                        outBuf[outIdx++] = dac;
                        outBuf[outIdx++] = dac;
                    #else
                        outBuf[outIdx++] = static_cast<uint16_t>(static_cast<int16_t>(sL));
                        outBuf[outIdx++] = static_cast<uint16_t>(static_cast<int16_t>(sR));
                    #endif
                }
            }

            size_t bytesWritten = 0;
            i2s_write(I2S_NUM_0, outBuf, outIdx * sizeof(uint16_t), &bytesWritten, portMAX_DELAY);
        }
    } while (loop && !_stopRequested);

    i2s_zero_dma_buffer(I2S_NUM_0);
    setAmpEnabled(false);
    if (!reader.useProgmem && reader.file) reader.file.close();
    return true;
#endif
}

bool AudioManager::playDfPlayerTrack(uint8_t trackId, bool loop) {
#if (AUDIO_BACKEND_DEFAULT != AUDIO_BACKEND_DFPLAYER)
    (void)trackId;
    (void)loop;
    return false;
#else
    if (!initHardwareBackend()) {
        setError("Inizializzazione UART DFPlayer Mini fallita.");
        return false;
    }
    uint8_t vol = static_cast<uint8_t>((ConfigManager::getConfig().audioVolume * 30U) / 100U);
    sendDfCommand(0x06, vol);
    vTaskDelay(pdMS_TO_TICKS(40));
    sendDfCommand(loop ? 0x08 : 0x03, trackId);

    uint32_t durationMs = loop ? 300000UL : 3500UL;
    uint32_t startMs = millis();
    while (!_stopRequested && (millis() - startMs < durationMs)) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
    sendDfCommand(0x16, 0);
    return true;
#endif
}

void AudioManager::audioTask(void* pvParameters) {
    (void)pvParameters;
    for (;;) {
        if (_playPending) {
            _playPending = false;
            AudioProfile prof = _pendingProfile;
            bool loop = _pendingLoop;

            bool ok = false;
            if (!_stopRequested) {
                if (prof == AudioProfile::BELL_3_RINGS_EMERGENCY) {
                    // Suono triplo di allarme italiano: ripete 3 volte la campanella normale
                    for (uint8_t rep = 0; rep < 3 && !_stopRequested; ++rep) {
                        #if (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_DFPLAYER)
                            ok = playDfPlayerTrack(profileToDfTrack(prof), false);
                        #else
                            ok = playWavFromLittleFs(profileToPath(prof), false);
                        #endif
                        if (!ok || _stopRequested) break;
                        if (rep < 2) {
                            for (uint8_t w = 0; w < 12 && !_stopRequested; ++w) {
                                vTaskDelay(pdMS_TO_TICKS(50)); // 600ms pausa tra squilli
                            }
                        }
                    }
                } else {
                    #if (AUDIO_BACKEND_DEFAULT == AUDIO_BACKEND_DFPLAYER)
                        ok = playDfPlayerTrack(profileToDfTrack(prof), loop);
                    #else
                        ok = playWavFromLittleFs(profileToPath(prof), loop);
                    #endif
                }
            }

            if (ok || _stopRequested) {
                if (_mutex && xSemaphoreTake(_mutex, portMAX_DELAY) == pdTRUE) {
                    _status.state = AudioState::IDLE;
                    _status.isLooping = false;
                    _status.errorMsg[0] = '\0';
                    xSemaphoreGive(_mutex);
                }
            }
            _stopRequested = false;
        }
        vTaskDelay(pdMS_TO_TICKS(25));
    }
}
