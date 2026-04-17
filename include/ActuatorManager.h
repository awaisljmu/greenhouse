#ifndef ACTUATOR_MANAGER_H
#define ACTUATOR_MANAGER_H

#include "Config.h"

// Holds the current on/off state of every output
struct RelayState {
    bool fanOn;
    bool pumpOn;
    bool growLightOn;
    bool systemOk;

    RelayState()
        : fanOn(false), pumpOn(false), growLightOn(false), systemOk(true) {}
};

// I only drive the hardware from here, I do not make any decisions.
// The decision logic sits in the main loop so these two concerns stay separate.
// The HW-316 relay module uses optocouplers so the ESP32 GPIO never touches
// the 5V actuator side directly.

class ActuatorManager {
private:
    RelayState _state;

public:
    void begin() {
        pinMode(PIN_RELAY_FAN,   OUTPUT);
        pinMode(PIN_RELAY_PUMP,  OUTPUT);
        pinMode(PIN_RELAY_LIGHT, OUTPUT);
        pinMode(PIN_LED_GREEN,   OUTPUT);
        pinMode(PIN_STATUS_FAN,  OUTPUT);
        pinMode(PIN_STATUS_PUMP, OUTPUT);
        allOff();
    }

    // Runs the control logic against current readings and thresholds.
    // Thresholds come in as parameters so Feature E edits take effect immediately.
    void update(float temp, float humidity, int soilMoisture, int lightLevel,
                float tempHighThresh = TEMP_HIGH_THRESHOLD,
                float humLowThresh   = HUMIDITY_LOW_THRESHOLD) {
        _state.fanOn       = false;
        _state.pumpOn      = false;
        _state.growLightOn = false;
        _state.systemOk    = true;

        if (temp > tempHighThresh) {
            _state.fanOn    = true;
            _state.systemOk = false;
        }

        if (soilMoisture < SOIL_DRY_THRESHOLD) {
            _state.pumpOn   = true;
            _state.systemOk = false;
        }

        if (lightLevel < LIGHT_LOW_THRESHOLD) {
            _state.growLightOn = true;
        }

        driveOutputs();
    }

    void allOff() {
        _state = RelayState();
        driveOutputs();
    }

    const RelayState& getState() const { return _state; }

    String getStatusString() const {
        String s = "Actuators: ";
        s += _state.systemOk    ? "OK "    : "";
        s += _state.fanOn       ? "FAN "   : "";
        s += _state.pumpOn      ? "PUMP "  : "";
        s += _state.growLightOn ? "LIGHT " : "";
        return s;
    }

private:
    void driveOutputs() {
        digitalWrite(PIN_RELAY_FAN,   _state.fanOn       ? RELAY_ON  : RELAY_OFF);
        digitalWrite(PIN_RELAY_PUMP,  _state.pumpOn      ? RELAY_ON  : RELAY_OFF);
        digitalWrite(PIN_RELAY_LIGHT, _state.growLightOn ? RELAY_OFF : RELAY_ON);

        digitalWrite(PIN_LED_GREEN,   _state.systemOk ? HIGH : LOW);
        digitalWrite(PIN_STATUS_FAN,  _state.fanOn    ? HIGH : LOW);
        digitalWrite(PIN_STATUS_PUMP, _state.pumpOn   ? LOW  : HIGH);
    }
};

#endif // ACTUATOR_MANAGER_H
