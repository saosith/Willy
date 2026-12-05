// config.h: every pin, timing and tuning number for Willy in one place.
// Pin map from FIRMWARE_HANDOFF.md / WillySchem.SchDoc. Do not change pins without asking Sao.
#pragma once
#include <stdint.h>

// ---- Pins (ESP32-C3 SuperMini) ----------------------------------------------
constexpr uint8_t PIN_EDGE_S1   = 0;   // TCRT5000, LOW = table, HIGH = edge
constexpr uint8_t PIN_EDGE_S2   = 1;
constexpr uint8_t PIN_EDGE_S3   = 2;   // strapping pin, pull-up keeps it high at boot
constexpr uint8_t PIN_EDGE_S4   = 8;   // strapping pin + onboard LED: check on the bench
constexpr uint8_t PIN_BUZZER    = 3;   // 2N3904 low-side, HIGH = on
constexpr uint8_t PIN_VSENSE    = 4;   // VBAT / 2 (100k / 100k)
constexpr uint8_t PIN_M1_IN1    = 5;   // DRV8833 AIN1
constexpr uint8_t PIN_M1_IN2    = 6;   // DRV8833 AIN2
constexpr uint8_t PIN_M2_IN1    = 7;   // DRV8833 BIN1
constexpr uint8_t PIN_M2_IN2    = 10;  // DRV8833 BIN2
constexpr uint8_t PIN_I2C_SDA   = 20;  // OLED SSD1309 at 0x3C
constexpr uint8_t PIN_I2C_SCL   = 21;

// ---- Network ----------------------------------------------------------------
constexpr const char* HOSTNAME        = "willy";   // also reachable as http://willy.local
constexpr uint16_t    HTTP_PORT       = 80;
constexpr uint32_t    WIFI_TRY_MS     = 10000;     // give each saved network this long, then try the next
// Networks are tried in order (D-014): home Wi-Fi first, iPhone hotspot as backup (secrets.h).
// On the hotspot Willy uses a fixed address so the Shortcuts URL never changes.
// iPhone hotspots always use 172.20.10.0/28: phone = .1, devices .2-.14.
constexpr uint8_t     HOTSPOT_IP[4]   = {172, 20, 10, 12};   // Shortcuts: http://172.20.10.12/...
constexpr uint8_t     HOTSPOT_GW[4]   = {172, 20, 10, 1};
constexpr uint8_t     HOTSPOT_MASK[4] = {255, 255, 255, 240};
// Many SuperMini boards have a weak antenna layout and fail to connect at full power.
// Lowering TX power to 8.5 dBm is the common fix. Set false to try full power.
constexpr bool        WIFI_LOW_TX_POWER = true;

// ---- Mood timing (D-012) ------------------------------------------------------
constexpr uint32_t ANNOYED_TO_ANGRY_MS   = 10000;   // app open 10 s -> angry   (Sao, 2026-12-05)
constexpr uint32_t ANGRY_TO_FURIOUS_MS   = 20000;   // app open 20 s -> furious (10 s later)
constexpr uint32_t RELIEVED_MS           = 3000;    // happy face after the app closes
// iOS can send "close" for the old app just before "open" for the new one when you
// switch apps. Wait this long after the last app closes before calming down.
constexpr uint32_t APP_CLOSE_GRACE_MS    = 1000;
// Reopen an app within 10 min and Willy picks up where he left off (e.g. still ANGRY)
// instead of starting over at ANNOYED. Time away does not count. Turning DND off resets it.
constexpr uint32_t REOPEN_MEMORY_MS      = 10UL * 60 * 1000;   // Sao, 2026-12-05 (D-015)

// ---- Sound (D-013) ------------------------------------------------------------
// The buzzer gets its own PWM timer: the LEDC driver shares a timer between channels
// with the same frequency AND resolution, and the buzzer changes frequency all the time.
// So the buzzer uses 10-bit resolution; the motors must use a different one (8-bit).
constexpr uint8_t  BUZZER_RES_BITS     = 10;
constexpr uint32_t BUZZER_DUTY         = 512;    // 512 of 1024 = 50 %, loudest. Lower = quieter
constexpr uint32_t ANNOYED_GAP_MS      = 3000;   // silence after each "hmph" (Sao)
constexpr uint32_t ANGRY_GAP_MIN_MS    = 1000;   // silence after each "RAAH! RAAH! grrr"
constexpr uint32_t ANGRY_GAP_MAX_MS    = 1500;
