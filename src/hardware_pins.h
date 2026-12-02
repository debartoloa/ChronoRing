#pragma once

#include <Arduino.h>

/**
 * @file hardware_pins.h
 * @brief Mappatura multi-board basata sul silicio (ESP32-S3, ESP32, ESP32-C3, ESP32-C6)
 *        e supporto autorilevamento Display / Headless.
 */

// Versione corrente del firmware ChronoRing (esposta su seriale, Dashboard Web e pagina OTA)
#define CHRONORING_FW_VERSION "1.6.6"
#ifndef FW_VERSION
    #define FW_VERSION CHRONORING_FW_VERSION
#endif

// Backend Audio selezionabili per PA / Filodiffusione
#define AUDIO_BACKEND_NONE      0
#define AUDIO_BACKEND_I2S       1
#define AUDIO_BACKEND_DFPLAYER  2

// Fallback identificativo univoco architettura se non passato da platformio.ini
#ifndef FW_TARGET_ID
    #if CONFIG_IDF_TARGET_ESP32S3
        #define FW_TARGET_ID "freenove_esp32s3_display"
    #elif CONFIG_IDF_TARGET_ESP32
        #define FW_TARGET_ID "esp32_classic_headless"
    #elif CONFIG_IDF_TARGET_ESP32C3
        #define FW_TARGET_ID "esp32_c3_headless"
    #else
        #define FW_TARGET_ID "esp32_unknown"
    #endif
#endif

// Flag globale definito in display_touch_driver.cpp che indica se il display/touch è fisicamente collegato
extern bool g_has_display;

// ============================================================================
// ALLOCAZIONE CORE FREERTOS (Dual-Core vs Single-Core RISC-V)
// ============================================================================
#if CONFIG_FREERTOS_UNICORE
    #define CHRONO_NET_CORE     0
    #define CHRONO_APP_CORE     0
#else
    #define CHRONO_NET_CORE     0
    #define CHRONO_APP_CORE     1
#endif

// ============================================================================
// CONFIGURAZIONE PIN MULTI-TARGET IN BASE AL SILICIO
// ============================================================================
#if CONFIG_IDF_TARGET_ESP32S3
    // --- FREENOVE FNK0104B (ESP32-S3-WROOM-1 N16R8) ---
    #define BOARD_TARGET_NAME   "ESP32-S3 (FNK0104B)"
    #define RELAY_PIN           44  // Pin RXD del connettore UART 4P (nessuna trasmissione ROM al boot)
    #define PIN_RGB_LED         42  // WS2812 On-board (-1 se assente)

    // 1. Display TFT IPS 2.8" 240x320 (Driver ILI9341V - 4-Wire SPI)
    #define PIN_LCD_MOSI        11
    #define PIN_LCD_MISO        13
    #define PIN_LCD_SCLK        12
    #define PIN_LCD_CS          10
    #define PIN_LCD_DC          46
    #define PIN_LCD_RST         -1  // Connesso a EN
    #define PIN_LCD_BL          45  // HIGH = ON

    // 2. Touch Screen Capacitivo (Controller FT6336G - I2C 0x38)
    #define PIN_TOUCH_SDA       16
    #define PIN_TOUCH_SCL       15
    #define PIN_TOUCH_INT       17
    #define PIN_TOUCH_RST       18
    #define TOUCH_I2C_ADDR      0x38

    // 3. Audio Filodiffusione (Codec ES8311 I2C 0x18 + Amp NS4150B su GPIO 1)
    #define AUDIO_BACKEND_DEFAULT       AUDIO_BACKEND_I2S
    #define AUDIO_I2S_USE_INTERNAL_DAC  0
    #define AUDIO_ES8311_ENABLED        1
    #define AUDIO_ES8311_I2C_ADDR       0x18
    #define PIN_AUDIO_AMP_EN            1   // Active LOW (LOW = Abilitato, HIGH = Muto)
    #define PIN_I2S_MCK                 4
    #define PIN_I2S_BCK                 5
    #define PIN_I2S_DIN                 6
    #define PIN_I2S_WS                  7
    #define PIN_I2S_DOUT                8

#elif CONFIG_IDF_TARGET_ESP32
    // --- ESP32 CLASSICO (WROOM-32 / WROVER) ---
    #define BOARD_TARGET_NAME   "ESP32 Classic"
    #define RELAY_PIN           4
    #define PIN_RGB_LED         -1

    #define PIN_LCD_MOSI        23
    #define PIN_LCD_MISO        19
    #define PIN_LCD_SCLK        18
    #define PIN_LCD_CS          15
    #define PIN_LCD_DC          2
    #define PIN_LCD_RST         -1
    #define PIN_LCD_BL          21

    #define PIN_TOUCH_SDA       33
    #define PIN_TOUCH_SCL       32
    #define PIN_TOUCH_INT       -1
    #define PIN_TOUCH_RST       25
    #define TOUCH_I2C_ADDR      0x38

    // 3. Audio Filodiffusione (DAC interno ESP32 su GPIO 25 verso ingresso AUX/Line-In)
    #define AUDIO_BACKEND_DEFAULT       AUDIO_BACKEND_I2S
    #define AUDIO_I2S_USE_INTERNAL_DAC  1
    #define AUDIO_ES8311_ENABLED        0
    #define PIN_AUDIO_DAC               25
    #define PIN_AUDIO_AMP_EN            -1

#elif CONFIG_IDF_TARGET_ESP32C3
    // --- ESP32-C3 (RISC-V Single-Core) ---
    #define BOARD_TARGET_NAME   "ESP32-C3 (RISC-V)"
    #define RELAY_PIN           2
    #define PIN_RGB_LED         8

    #define PIN_LCD_MOSI        -1
    #define PIN_LCD_MISO        -1
    #define PIN_LCD_SCLK        -1
    #define PIN_LCD_CS          -1
    #define PIN_LCD_DC          -1
    #define PIN_LCD_RST         -1
    #define PIN_LCD_BL          -1

    #define PIN_TOUCH_SDA       -1
    #define PIN_TOUCH_SCL       -1
    #define PIN_TOUCH_INT       -1
    #define PIN_TOUCH_RST       -1
    #define TOUCH_I2C_ADDR      0x38

    // 3. Audio Filodiffusione (Modulo esterno DFPlayer Mini su UART1)
    #define AUDIO_BACKEND_DEFAULT       AUDIO_BACKEND_DFPLAYER
    #define AUDIO_I2S_USE_INTERNAL_DAC  0
    #define AUDIO_ES8311_ENABLED        0
    #define PIN_DFPLAYER_RX             20
    #define PIN_DFPLAYER_TX             21
    #define PIN_AUDIO_AMP_EN            -1

#elif CONFIG_IDF_TARGET_ESP32C6
    // --- ESP32-C6 (RISC-V) ---
    #define BOARD_TARGET_NAME   "ESP32-C6 (RISC-V)"
    #define RELAY_PIN           15
    #define PIN_RGB_LED         8

    #define PIN_LCD_MOSI        -1
    #define PIN_LCD_MISO        -1
    #define PIN_LCD_SCLK        -1
    #define PIN_LCD_CS          -1
    #define PIN_LCD_DC          -1
    #define PIN_LCD_RST         -1
    #define PIN_LCD_BL          -1

    #define PIN_TOUCH_SDA       -1
    #define PIN_TOUCH_SCL       -1
    #define PIN_TOUCH_INT       -1
    #define PIN_TOUCH_RST       -1
    #define TOUCH_I2C_ADDR      0x38

    // 3. Audio Filodiffusione (Modulo esterno DFPlayer Mini su UART1)
    #define AUDIO_BACKEND_DEFAULT       AUDIO_BACKEND_DFPLAYER
    #define AUDIO_I2S_USE_INTERNAL_DAC  0
    #define AUDIO_ES8311_ENABLED        0
    #define PIN_DFPLAYER_RX             20
    #define PIN_DFPLAYER_TX             21
    #define PIN_AUDIO_AMP_EN            -1

#else
    #define BOARD_TARGET_NAME   "ESP32 Generic"
    #define RELAY_PIN           4
    #define PIN_RGB_LED         -1
    #define PIN_LCD_MOSI        -1
    #define PIN_LCD_MISO        -1
    #define PIN_LCD_SCLK        -1
    #define PIN_LCD_CS          -1
    #define PIN_LCD_DC          -1
    #define PIN_LCD_RST         -1
    #define PIN_LCD_BL          -1
    #define PIN_TOUCH_SDA       -1
    #define PIN_TOUCH_SCL       -1
    #define PIN_TOUCH_INT       -1
    #define PIN_TOUCH_RST       -1
    #define TOUCH_I2C_ADDR      0x38

    #define AUDIO_BACKEND_DEFAULT       AUDIO_BACKEND_NONE
    #define AUDIO_I2S_USE_INTERNAL_DAC  0
    #define AUDIO_ES8311_ENABLED        0
    #define PIN_AUDIO_AMP_EN            -1
#endif

// Alias e polarità del modulo Relè
#define PIN_RELAY_TRIGGER       RELAY_PIN
#define RELAY_ACTIVE_LOW        false // false = Active HIGH (0V riposo, 3.3V attivo); true = Active LOW
#define LCD_BL_ACTIVE_LEVEL     HIGH
