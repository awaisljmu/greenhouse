#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// =============================================================
// PIN ASSIGNMENTS
// =============================================================

// Sensor inputs
constexpr uint8_t PIN_DHT         = 4;    // DHT22 data line
constexpr uint8_t PIN_SOIL        = 34;   // Soil moisture ADC1_CH6
constexpr uint8_t PIN_LDR         = 35;   // Light sensor ADC1_CH7
// GPIO 34-39 are input only on the ESP32, no pull-up available

// Relay outputs — HW-316 module, optocoupler isolated
// Gives me the level shifting I need between 3.3V GPIO and 5V actuators
constexpr uint8_t PIN_RELAY_FAN   = 25;   // CH2 — fan motor
constexpr uint8_t PIN_RELAY_PUMP  = 26;   // CH3 — water pump
constexpr uint8_t PIN_RELAY_LIGHT = 27;   // CH4 — grow light LED
// CH1 is spare

// Status LEDs driven straight from GPIO, no relay needed
constexpr uint8_t PIN_LED_GREEN   = 2;    // System OK
constexpr uint8_t PIN_STATUS_FAN  = 15;   // Mirrors fan state
constexpr uint8_t PIN_STATUS_PUMP = 16;   // Mirrors pump state

// HW-316 is wired active HIGH
constexpr uint8_t RELAY_ON  = HIGH;
constexpr uint8_t RELAY_OFF = LOW;

// I2C — LCD1602 with PCF8574 backpack
constexpr uint8_t PIN_I2C_SDA     = 21;
constexpr uint8_t PIN_I2C_SCL     = 22;

// SPI — SD card on VSPI bus
constexpr uint8_t PIN_SD_CS       = 5;
constexpr uint8_t PIN_SD_SCK      = 18;
constexpr uint8_t PIN_SD_MISO     = 19;
constexpr uint8_t PIN_SD_MOSI     = 23;

// User buttons
constexpr uint8_t PIN_BTN_MODE    = 13;   // Short press = cycle, long press = edit
constexpr uint8_t PIN_BTN_ADJUST  = 14;   // Increment value when in edit mode

// =============================================================
// THRESHOLDS
// =============================================================
// These are the defaults. Feature E lets the user change them at runtime.

constexpr float TEMP_HIGH_THRESHOLD     = 30.0f;
constexpr float TEMP_LOW_THRESHOLD      = 10.0f;

constexpr float HUMIDITY_HIGH_THRESHOLD = 80.0f;
constexpr float HUMIDITY_LOW_THRESHOLD  = 40.0f;

// Soil moisture is 12-bit ADC (0-4095)
constexpr int SOIL_DRY_THRESHOLD        = 1500;
constexpr int SOIL_WET_THRESHOLD        = 3000;

// LDR is inverted in software so low value = low light
constexpr int LIGHT_LOW_THRESHOLD       = 1000;
constexpr int LIGHT_NIGHT_THRESHOLD     = 500;

// =============================================================
// TIMING
// =============================================================

constexpr unsigned long SENSOR_READ_INTERVAL_MS    = 2000;   // DHT22 needs at least 2s between reads
constexpr unsigned long SERIAL_LOG_INTERVAL_MS     = 5000;
constexpr unsigned long DATA_LOG_INTERVAL_MS       = 60000;
constexpr unsigned long DISPLAY_UPDATE_INTERVAL_MS = 2000;
constexpr unsigned long DEBOUNCE_DELAY_MS          = 200;
constexpr unsigned long LONG_PRESS_MS              = 1000;
constexpr float         EDIT_STEP_TEMP             = 0.5f;
constexpr float         EDIT_STEP_HUMIDITY         = 1.0f;

// 24h of 1-minute samples
constexpr size_t MAX_LOG_ENTRIES = 1440;

// =============================================================
// MISC
// =============================================================

#define DHT_TYPE DHT22

constexpr uint8_t LCD_I2C_ADDR = 0x27;
constexpr uint8_t LCD_COLS     = 16;
constexpr uint8_t LCD_ROWS     = 2;

#define WIFI_SSID     "wifi" //
#define WIFI_PASSWORD "pw" //

constexpr unsigned long SD_LOG_INTERVAL_MS = 60000;

#endif // CONFIG_H
