#ifndef THRESHOLD_EDITOR_H
#define THRESHOLD_EDITOR_H

#include "Config.h"

enum class EditField : uint8_t {
    TEMP_LOW, TEMP_HIGH, HUM_LOW, HUM_HIGH, FIELD_COUNT
};

// Manages the two-button threshold editing interface (Feature E).
// MODE button cycles through fields, ADJUST increments the value.
// I keep a separate working copy while editing so nothing changes
// until the user confirms with a long press.

class ThresholdEditor {
private:
    float _tempHigh, _tempLow, _humHigh, _humLow;       // live values
    float _wTempHigh, _wTempLow, _wHumHigh, _wHumLow;   // working copy during edit

    EditField     _field;
    bool          _editing;
    bool          _lastAdjState;
    unsigned long _lastAdjTime;

public:
    ThresholdEditor()
        : _tempHigh(TEMP_HIGH_THRESHOLD), _tempLow(TEMP_LOW_THRESHOLD),
          _humHigh(HUMIDITY_HIGH_THRESHOLD), _humLow(HUMIDITY_LOW_THRESHOLD),
          _wTempHigh(TEMP_HIGH_THRESHOLD), _wTempLow(TEMP_LOW_THRESHOLD),
          _wHumHigh(HUMIDITY_HIGH_THRESHOLD), _wHumLow(HUMIDITY_LOW_THRESHOLD),
          _field(EditField::TEMP_LOW), _editing(false),
          _lastAdjState(HIGH), _lastAdjTime(0) {}

    void begin() { pinMode(PIN_BTN_ADJUST, INPUT_PULLUP); }

    void startEditing() {
        _wTempHigh = _tempHigh; _wTempLow = _tempLow;
        _wHumHigh  = _humHigh;  _wHumLow  = _humLow;
        _field     = EditField::TEMP_LOW;
        _editing   = true;
        Serial.println("[EDIT] Entered edit mode");
    }

    void confirmEdits() {
        _tempHigh = _wTempHigh; _tempLow = _wTempLow;
        _humHigh  = _wHumHigh;  _humLow  = _wHumLow;
        _editing  = false;
        Serial.println("[EDIT] Thresholds saved:");
        Serial.print("  Temp: "); Serial.print(_tempLow, 1);
        Serial.print(" - ");      Serial.println(_tempHigh, 1);
        Serial.print("  Hum:  "); Serial.print(_humLow, 1);
        Serial.print(" - ");      Serial.println(_humHigh, 1);
    }

    void cancelEdits() { _editing = false; }

    void nextField() {
        uint8_t n = (static_cast<uint8_t>(_field) + 1)
                    % static_cast<uint8_t>(EditField::FIELD_COUNT);
        _field = static_cast<EditField>(n);
        Serial.print("[EDIT] Field: "); Serial.println(getFieldName());
    }

    void updateAdjustButton(unsigned long now) {
        if (!_editing) return;
        bool state = digitalRead(PIN_BTN_ADJUST);
        if (state == LOW && _lastAdjState == HIGH &&
            (now - _lastAdjTime) > DEBOUNCE_DELAY_MS) {
            _lastAdjTime = now;
            incrementField();
        }
        _lastAdjState = state;
    }

    float getTempHigh() const { return _tempHigh; }
    float getTempLow()  const { return _tempLow; }
    float getHumHigh()  const { return _humHigh; }
    float getHumLow()   const { return _humLow; }

    float getEditTempHigh() const { return _wTempHigh; }
    float getEditTempLow()  const { return _wTempLow; }
    float getEditHumHigh()  const { return _wHumHigh; }
    float getEditHumLow()   const { return _wHumLow; }

    EditField getCurrentField() const { return _field; }
    bool      isEditing()       const { return _editing; }

    uint8_t getEditScreenIndex() const {
        return (_field == EditField::TEMP_LOW ||
                _field == EditField::TEMP_HIGH) ? 0 : 1;
    }

    uint8_t getEditCursorPos() const {
        return (_field == EditField::TEMP_LOW ||
                _field == EditField::HUM_LOW) ? 0 : 1;
    }

    const char* getFieldName() const {
        switch (_field) {
            case EditField::TEMP_LOW:  return "Temp Low";
            case EditField::TEMP_HIGH: return "Temp High";
            case EditField::HUM_LOW:   return "Hum Low";
            case EditField::HUM_HIGH:  return "Hum High";
            default:                   return "Unknown";
        }
    }

private:
    void incrementField() {
        switch (_field) {
            case EditField::TEMP_LOW:
                _wTempLow += EDIT_STEP_TEMP;
                if (_wTempLow >= _wTempHigh || _wTempLow > 40.0f) _wTempLow = 0.0f;
                break;
            case EditField::TEMP_HIGH:
                _wTempHigh += EDIT_STEP_TEMP;
                if (_wTempHigh > 40.0f) _wTempHigh = _wTempLow + EDIT_STEP_TEMP;
                break;
            case EditField::HUM_LOW:
                _wHumLow += EDIT_STEP_HUMIDITY;
                if (_wHumLow >= _wHumHigh || _wHumLow > 100.0f) _wHumLow = 0.0f;
                break;
            case EditField::HUM_HIGH:
                _wHumHigh += EDIT_STEP_HUMIDITY;
                if (_wHumHigh > 100.0f) _wHumHigh = _wHumLow + EDIT_STEP_HUMIDITY;
                break;
            default: break;
        }
    }
};

#endif // THRESHOLD_EDITOR_H
