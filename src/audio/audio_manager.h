#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

/**
 * @file audio_manager.h
 * @brief Gestore riproduzione audio multi-traccia per Filodiffusione (PA) con
 *        sincronizzazione Relè Priority/Override (-300ms / +300ms) e backend multi-target
 *        (I2S ES8311 su ESP32-S3, DAC interno GPIO25 su ESP32 Classic, DFPlayer Mini su ESP32-C3).
 */

enum class AudioProfile : uint8_t {
    RELAY_ONLY              = 0, // Solo relè tradizionale senza audio
    BELL_STANDARD           = 1, // Campanella 1 (Normale)
    BELL_ALT                = 2, // Campanella 2 (Alternativa)
    BELL_3_RINGS_EMERGENCY  = 3, // Allarme 3 squilli (3x Campanella 1)
    VOICE_EVACUATE          = 4  // Avviso parlato: Allarme, evacuare l'istituto
};

enum class AudioState : uint8_t {
    IDLE = 0,
    PLAYING,
    STOPPING,
    ERROR
};

struct AudioStatus {
    AudioState state;
    AudioProfile activeProfile;
    char profileName[40];
    bool isLooping;
    char backendName[32];
    char errorMsg[96];
};

class AudioManager {
public:
    static constexpr uint32_t RELAY_PRE_ROLL_MS  = 300;
    static constexpr uint32_t RELAY_POST_ROLL_MS = 300;

    static void begin();
    static bool play(AudioProfile profile, bool loop = false);
    static void stop();
    static bool isPlaying();
    static AudioStatus getStatus();

    static const char* profileToName(AudioProfile p);
    static const char* profileToPath(AudioProfile p);
    static uint8_t profileToDfTrack(AudioProfile p);
    static const char* stateToString(AudioState s);
    static bool fileExists(AudioProfile p);
    static bool getEmbeddedWav(AudioProfile p, const uint8_t*& outData, size_t& outLen);

private:
    static AudioStatus _status;
    static SemaphoreHandle_t _mutex;
    static TaskHandle_t _audioTaskHandle;
    static volatile bool _stopRequested;
    static volatile bool _playPending;
    static volatile AudioProfile _pendingProfile;
    static volatile bool _pendingLoop;
    static bool _hwInitialized;

    static void audioTask(void* pvParameters);
    static bool initHardwareBackend();
    static void setAmpEnabled(bool enabled);
    static bool playWavFromLittleFs(const char* path, bool loop);
    static bool playDfPlayerTrack(uint8_t trackId, bool loop);
    static void setError(const char* msg);
};
