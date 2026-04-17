#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include "Config.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <esp_int_wdt.h>
#include <esp_task_wdt.h>

// All the screens I cycle through
enum class Screen : uint8_t {
    LIVE_READINGS,
    MIN_MAX,
    MODE_STATUS,
    EDIT_TEMP,
    EDIT_HUMIDITY,
    SCREEN_COUNT
};

// Handles everything going to the LCD. I do not make decisions here,
// I just format and write whatever I am given.

class DisplayManager {
private:
    LiquidCrystal_I2C _lcd;
    Screen            _active;
    bool              _dirty;

    float  _temp, _humidity;
    int    _soil, _light;
    float  _minTemp, _maxTemp, _minHum, _maxHum;
    String _modeName;
    String _dayNightStr;
    bool   _fanOn, _pumpOn, _growLightOn;

    float   _editTempHigh, _editTempLow;
    float   _editHumHigh,  _editHumLow;
    uint8_t _cursorPos;

public:
    DisplayManager()
        : _lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS),
          _active(Screen::LIVE_READINGS),
          _dirty(true),
          _temp(0), _humidity(0), _soil(0), _light(0),
          _minTemp(0), _maxTemp(0), _minHum(0), _maxHum(0),
          _modeName("MONITOR"), _dayNightStr(""),
          _fanOn(false), _pumpOn(false), _growLightOn(false),
          _editTempHigh(TEMP_HIGH_THRESHOLD), _editTempLow(TEMP_LOW_THRESHOLD),
          _editHumHigh(HUMIDITY_HIGH_THRESHOLD), _editHumLow(HUMIDITY_LOW_THRESHOLD),
          _cursorPos(0) {}

    void begin() {
        Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
        Wire.setClock(50000);  // I dropped this to 50kHz — more reliable when Wi-Fi is active
        Wire.setTimeout(1000);

        _lcd.init();    yield();
        _lcd.backlight(); yield();

        _lcd.setCursor(0, 0); _lcd.print("  GREENHOUSE  "); yield();
        _lcd.setCursor(0, 1); _lcd.print("  CONTROLLER  "); yield();
        delay(800); yield();
        _lcd.clear(); yield();
        _dirty = true;
    }

    void setLiveReadings(float temp, float hum, int soil, int light) {
        if (_temp != temp || _humidity != hum || _soil != soil || _light != light) {
            _temp = temp; _humidity = hum; _soil = soil; _light = light;
            if (_active == Screen::LIVE_READINGS) _dirty = true;
        }
    }

    void setMinMax(float minT, float maxT, float minH, float maxH) {
        _minTemp = minT; _maxTemp = maxT; _minHum = minH; _maxHum = maxH;
        if (_active == Screen::MIN_MAX) _dirty = true;
    }

    void setActuatorStatus(bool fan, bool pump, bool growLight) {
        _fanOn = fan; _pumpOn = pump; _growLightOn = growLight;
    }

    void setModeInfo(const String& name, const String& dayNight) {
        if (_modeName != name || _dayNightStr != dayNight) {
            _modeName = name; _dayNightStr = dayNight;
            if (_active == Screen::MODE_STATUS) _dirty = true;
        }
    }

    void nextScreen() {
        uint8_t n = (static_cast<uint8_t>(_active) + 1)
                    % static_cast<uint8_t>(Screen::SCREEN_COUNT);
        _active = static_cast<Screen>(n);
        _dirty  = true;
    }

    void setScreen(Screen s) {
        if (_active != s) { _active = s; _dirty = true; }
    }

    Screen getActiveScreen() const { return _active; }

    void setEditValues(float tHigh, float tLow, float hHigh, float hLow) {
        _editTempHigh = tHigh; _editTempLow = tLow;
        _editHumHigh  = hHigh; _editHumLow  = hLow;
        _dirty = true;
    }

    void   setCursorPos(uint8_t pos) { _cursorPos = pos; _dirty = true; }
    uint8_t getCursorPos() const     { return _cursorPos; }

    void draw() {
        if (!_dirty) return;
        _dirty = false;

        // I have to remove this task from the watchdog before writing to the LCD.
        // LiquidCrystal_I2C sends multiple I2C transactions per character and with
        // Wi-Fi active the cumulative time trips the WDT.
        esp_task_wdt_delete(NULL);

        switch (_active) {
            case Screen::LIVE_READINGS: drawLive();        break;
            case Screen::MIN_MAX:       drawMinMax();      break;
            case Screen::MODE_STATUS:   drawMode();        break;
            case Screen::EDIT_TEMP:     drawEditTemp();    break;
            case Screen::EDIT_HUMIDITY: drawEditHumidity();break;
            default: break;
        }

        esp_task_wdt_add(NULL);
        yield();
    }

    void forceRedraw() { _dirty = true; }

private:
    // Writes a padded 16-char line so I never need to call lcd.clear()
    void writeLine(uint8_t row, const String& text) {
        _lcd.setCursor(0, row);
        char buf[17];
        memset(buf, ' ', 16);
        buf[16] = '\0';
        int len = min((int)text.length(), 16);
        memcpy(buf, text.c_str(), len);
        _lcd.print(buf);
        yield();
    }

    void drawLive() {
        String row0 = "T:" + String(_temp, 1) + "C H:" + String(_humidity, 1) + "%";
        String row1 = "S:" + String(_soil) + " L:" + String(_light);
        while (row1.length() < 14) row1 += " ";
        row1 += (_fanOn ? "F" : (_pumpOn ? "P" : " "));
        row1 += (_growLightOn ? "G" : " ");
        writeLine(0, row0);
        writeLine(1, row1);
    }

    void drawMinMax() {
        writeLine(0, "T:" + String(_minTemp, 1) + "-" + String(_maxTemp, 1) + "C");
        writeLine(1, "H:" + String(_minHum, 1)  + "-" + String(_maxHum, 1)  + "%");
    }

    void drawMode() {
        writeLine(0, "Mode:" + _modeName);
        writeLine(1, _dayNightStr.length() > 0 ? _dayNightStr : "No D/N data yet");
    }

    void drawEditTemp() {
        writeLine(0, "Edit Temp Range");
        String row = "";
        row += (_cursorPos == 0 ? ">" : " ");
        row += "L:" + String(_editTempLow, 1) + " ";
        row += (_cursorPos == 1 ? ">" : " ");
        row += "H:" + String(_editTempHigh, 1);
        writeLine(1, row);
    }

    void drawEditHumidity() {
        writeLine(0, "Edit Hum Range");
        String row = "";
        row += (_cursorPos == 0 ? ">" : " ");
        row += "L:" + String(_editHumLow, 1) + " ";
        row += (_cursorPos == 1 ? ">" : " ");
        row += "H:" + String(_editHumHigh, 1);
        writeLine(1, row);
    }
};

#endif // DISPLAY_MANAGER_H
