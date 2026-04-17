#ifndef SENSOR_BASE_H
#define SENSOR_BASE_H

#include <Arduino.h>

// Holds a single reading along with whether it actually came back valid
struct SensorReading {
    float  value;
    bool   valid;
    String unit;

    SensorReading() : value(0.0f), valid(false), unit("") {}
    SensorReading(float v, bool ok, const String& u)
        : value(v), valid(ok), unit(u) {}
};

// Common interface for all sensors so I can treat them uniformly
class SensorBase {
public:
    virtual ~SensorBase() = default;
    virtual void begin() = 0;
    virtual SensorReading read() = 0;
    virtual const char* getName() const = 0;
};

#endif // SENSOR_BASE_H
