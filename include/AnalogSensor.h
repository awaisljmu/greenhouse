#ifndef ANALOG_SENSOR_H
#define ANALOG_SENSOR_H

#include "SensorBase.h"

// Generic analog sensor for soil moisture and the LDR.
// I used ADC1 pins (GPIO 32-39) throughout because ADC2 is disabled when Wi-Fi is active.
// The invert flag is there because the soil sensor reads high when dry,
// so I flip it in software to make low always mean low stimulus.

class AnalogSensor : public SensorBase {
private:
    uint8_t     _pin;
    const char* _label;
    String      _unit;
    bool        _invert;

public:
    AnalogSensor(uint8_t pin, const char* label, const String& unit = "raw",
                 bool invert = false)
        : _pin(pin), _label(label), _unit(unit), _invert(invert) {}

    void begin() override {
        analogSetPinAttenuation(_pin, ADC_11db);
    }

    SensorReading read() override {
        int raw = analogRead(_pin);
        if (_invert) raw = 4095 - raw;
        return SensorReading(static_cast<float>(raw), true, _unit);
    }

    const char* getName() const override { return _label; }
};

#endif // ANALOG_SENSOR_H
