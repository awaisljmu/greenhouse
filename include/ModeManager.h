#ifndef MODE_MANAGER_H
#define MODE_MANAGER_H

#include "Config.h"

enum class SystemMode : uint8_t {
    MONITOR,
    LOG_VIEW,
    ALERT,
    NIGHT,
    EDIT,
    MODE_COUNT
};

// Tracks day/night transitions using hysteresis so it does not oscillate
// at marginal light levels. I enter night below 500 and exit above 700.
class DayNightTracker {
private:
    bool          _isNight;
    unsigned long _lastSwitchTime;
    unsigned long _lastDayMs;
    unsigned long _lastNightMs;

    static constexpr int ENTER_NIGHT = LIGHT_NIGHT_THRESHOLD;
    static constexpr int EXIT_NIGHT  = LIGHT_NIGHT_THRESHOLD + 200;

public:
    DayNightTracker()
        : _isNight(false), _lastSwitchTime(0),
          _lastDayMs(0), _lastNightMs(0) {}

    bool update(int light, unsigned long now) {
        bool changed = false;

        if (!_isNight && light < ENTER_NIGHT) {
            _lastDayMs      = now - _lastSwitchTime;
            _lastSwitchTime = now;
            _isNight        = true;
            changed         = true;
        } else if (_isNight && light > EXIT_NIGHT) {
            _lastNightMs    = now - _lastSwitchTime;
            _lastSwitchTime = now;
            _isNight        = false;
            changed         = true;
        }
        return changed;
    }

    bool isNight() const { return _isNight; }

    String getDurationString() const {
        return "D:" + fmt(_lastDayMs) + " N:" + fmt(_lastNightMs);
    }

    unsigned long getLastDayMs()   const { return _lastDayMs; }
    unsigned long getLastNightMs() const { return _lastNightMs; }

private:
    static String fmt(unsigned long ms) {
        if (ms == 0) return "--:--";
        unsigned long mins  = ms / 60000;
        unsigned long hrs   = mins / 60;
        mins               %= 60;
        String s = "";
        if (hrs  < 10) s += "0"; s += String(hrs)  + ":";
        if (mins < 10) s += "0"; s += String(mins);
        return s;
    }
};

// FSM for the system operating mode.
// Button short press cycles through user modes.
// Night mode kicks in automatically from the LDR reading.
class ModeManager {
private:
    SystemMode      _mode;
    SystemMode      _prevUserMode;
    DayNightTracker _dayNight;

    bool          _lastBtnState;
    unsigned long _lastBtnTime;
    bool          _btnFired;

public:
    ModeManager()
        : _mode(SystemMode::MONITOR),
          _prevUserMode(SystemMode::MONITOR),
          _lastBtnState(HIGH),
          _lastBtnTime(0),
          _btnFired(false) {}

    void begin() {
        pinMode(PIN_BTN_MODE, INPUT_PULLUP);
    }

    void update(int light, unsigned long now) {
        pollButton(now);

        bool changed = _dayNight.update(light, now);
        if (changed) {
            if (_dayNight.isNight()) {
                if (_mode != SystemMode::NIGHT) _prevUserMode = _mode;
                _mode = SystemMode::NIGHT;
                Serial.println("[MODE] Auto -> NIGHT");
            } else {
                _mode = _prevUserMode;
                Serial.print("[MODE] Auto -> "); Serial.println(getModeName());
            }
        }

        if (_btnFired) {
            _btnFired = false;
            onButtonPress();
        }
    }

    void enterEditMode() {
        if (_mode != SystemMode::EDIT) {
            _prevUserMode = _mode;
            _mode = SystemMode::EDIT;
            Serial.println("[MODE] -> EDIT");
        }
    }

    void exitEditMode() {
        _mode = _prevUserMode;
        Serial.print("[MODE] EDIT -> "); Serial.println(getModeName());
    }

    SystemMode getCurrentMode()          const { return _mode; }
    bool       isNight()                 const { return _dayNight.isNight(); }
    const DayNightTracker& getDayNight() const { return _dayNight; }

    const char* getModeName() const {
        switch (_mode) {
            case SystemMode::MONITOR:  return "MONITOR";
            case SystemMode::LOG_VIEW: return "LOG VIEW";
            case SystemMode::ALERT:    return "ALERT";
            case SystemMode::NIGHT:    return "NIGHT";
            case SystemMode::EDIT:     return "EDIT";
            default:                   return "UNKNOWN";
        }
    }

private:
    void pollButton(unsigned long now) {
        bool state = digitalRead(PIN_BTN_MODE);
        if (state == LOW && _lastBtnState == HIGH &&
            (now - _lastBtnTime) > DEBOUNCE_DELAY_MS) {
            _btnFired   = true;
            _lastBtnTime = now;
        }
        _lastBtnState = state;
    }

    void onButtonPress() {
        if (_mode == SystemMode::NIGHT || _mode == SystemMode::EDIT) return;

        switch (_mode) {
            case SystemMode::MONITOR:  _mode = SystemMode::LOG_VIEW; break;
            case SystemMode::LOG_VIEW: _mode = SystemMode::ALERT;    break;
            case SystemMode::ALERT:    _mode = SystemMode::MONITOR;  break;
            default:                   _mode = SystemMode::MONITOR;  break;
        }

        _prevUserMode = _mode;
        Serial.print("[MODE] Button -> "); Serial.println(getModeName());
    }
};

#endif // MODE_MANAGER_H
