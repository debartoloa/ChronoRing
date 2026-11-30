#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

/**
 * @file ota_updater.h
 * @brief Client HTTPS asincrono per verifica e aggiornamento OTA automatico da GitHub
 *        basato su firmware/manifest.json e filtrato rigidamente per FW_TARGET_ID.
 */

enum class GitHubOtaState : uint8_t {
    IDLE = 0,
    CHECKING,
    AVAILABLE,
    UP_TO_DATE,
    DOWNLOADING,
    FLASHING,
    SUCCESS,
    ERROR
};

struct GitHubOtaStatus {
    GitHubOtaState state;
    char remoteVersion[24];
    char releaseNotes[240];
    char downloadUrl[224];
    uint32_t remoteSize;
    uint32_t bytesWritten;
    uint32_t totalBytes;
    uint8_t progressPct;
    char errorMsg[128];
};

class OtaUpdater {
public:
    static constexpr const char* MANIFEST_HOST = "raw.githubusercontent.com";
    static constexpr const char* MANIFEST_URL =
        "https://raw.githubusercontent.com/debartoloa/ChronoRing/main/firmware/manifest.json";

    static void begin();
    static bool requestCheck();
    static bool requestInstall();
    static GitHubOtaStatus getStatus();
    static const char* stateToString(GitHubOtaState state);

private:
    static GitHubOtaStatus _status;
    static SemaphoreHandle_t _mutex;
    static volatile bool _taskRunning;
    static volatile uint8_t _pendingAction; // 1 = check, 2 = install

    static void otaTask(void* pvParameters);
    static bool checkManifestInternal();
    static bool downloadAndFlashInternal();
    static int compareSemVer(const char* a, const char* b);
    static void setErrorState(const char* msg);
};
