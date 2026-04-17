#ifndef TEMP_HUMIDITY_SENSOR_H
#define TEMP_HUMIDITY_SENSOR_H

#include "SensorBase.h"
#include "Config.h"
#include <DHT.h>

// Wraps the DHT22. It sends 40 bits over a single wire — 16 for humidity,
// 16 for temperature, 8 checksum. The library handles the timing for me.
// Important: I need at least 2 seconds between reads or it returns NaN.

class TempHumiditySensor : public SensorBase {
private:
    DHT   _dht;
    float _lastTemp;
    float _lastHum;
    bool  _lastValid;

public:
    TempHumiditySensor()
        : _dht(PIN_DHT, DHT_TYPE),
          _lastTemp(0.0f), _lastHum(0.0f), _lastValid(false) {}

    void begin() override {
        _dht.begin();
    }

    // Returns temperature. Call readHumidity() separately to get the humidity
    // from the same reading — no need to hit the sensor twice.
    SensorReading read() override {
        float temp = _dht.readTemperature();
        float hum  = _dht.readHumidity();

        if (isnan(temp) || isnan(hum)) {
            _lastValid = false;
            return SensorReading(0.0f, false, "C");
        }

        _lastTemp  = temp;
        _lastHum   = hum;
        _lastValid = true;
        return SensorReading(temp, true, "C");
    }

    SensorReading readHumidity() {
        if (!_lastValid) return SensorReading(0.0f, false, "%");
        return SensorReading(_lastHum, true, "%");
    }

    float getLastTemp() const { return _lastTemp; }
    float getLastHum()  const { return _lastHum; }
    bool  isValid()     const { return _lastValid; }

    const char* getName() const override { return "DHT22"; }
};

#endif // TEMP_HUMIDITY_SENSOR_H
