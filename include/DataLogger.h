#ifndef DATA_LOGGER_H
#define DATA_LOGGER_H

#include "Config.h"

// One snapshot of everything at a given moment
struct DataPoint {
    unsigned long timestamp;
    float         temperature;
    float         humidity;
    int           soilMoisture;
    int           lightLevel;
    bool          fanOn;
    bool          pumpOn;
    bool          growLightOn;

    DataPoint()
        : timestamp(0), temperature(0), humidity(0),
          soilMoisture(0), lightLevel(0),
          fanOn(false), pumpOn(false), growLightOn(false) {}
};

// I used a circular buffer here so when it fills up it just overwrites
// the oldest entry automatically — 1440 entries covers exactly 24h at
// one reading per minute. At ~28 bytes each that is about 40KB which
// the ESP32 handles fine with its 520KB of SRAM.

class DataLogger {
private:
    DataPoint _buffer[MAX_LOG_ENTRIES];
    size_t    _head;
    size_t    _count;

public:
    DataLogger() : _head(0), _count(0) {}

    void addEntry(float temp, float humidity, int soil, int light,
                  bool fan, bool pump, bool growLight) {
        DataPoint dp;
        dp.timestamp    = millis();
        dp.temperature  = temp;
        dp.humidity     = humidity;
        dp.soilMoisture = soil;
        dp.lightLevel   = light;
        dp.fanOn        = fan;
        dp.pumpOn       = pump;
        dp.growLightOn  = growLight;

        _buffer[_head] = dp;
        _head = (_head + 1) % MAX_LOG_ENTRIES;
        if (_count < MAX_LOG_ENTRIES) _count++;
    }

    float getMinTemp() const {
        if (_count == 0) return 0.0f;
        float mn = _buffer[0].temperature;
        for (size_t i = 1; i < _count; i++)
            if (_buffer[i].temperature < mn) mn = _buffer[i].temperature;
        return mn;
    }

    float getMaxTemp() const {
        if (_count == 0) return 0.0f;
        float mx = _buffer[0].temperature;
        for (size_t i = 1; i < _count; i++)
            if (_buffer[i].temperature > mx) mx = _buffer[i].temperature;
        return mx;
    }

    float getMinHumidity() const {
        if (_count == 0) return 0.0f;
        float mn = _buffer[0].humidity;
        for (size_t i = 1; i < _count; i++)
            if (_buffer[i].humidity < mn) mn = _buffer[i].humidity;
        return mn;
    }

    float getMaxHumidity() const {
        if (_count == 0) return 0.0f;
        float mx = _buffer[0].humidity;
        for (size_t i = 1; i < _count; i++)
            if (_buffer[i].humidity > mx) mx = _buffer[i].humidity;
        return mx;
    }

    size_t getCount()    const { return _count; }
    size_t getCapacity() const { return MAX_LOG_ENTRIES; }

    // Index 0 is the oldest available entry
    const DataPoint& getEntry(size_t index) const {
        size_t origin   = (_count < MAX_LOG_ENTRIES) ? 0 : _head;
        size_t actual   = (origin + index) % MAX_LOG_ENTRIES;
        return _buffer[actual];
    }

    void printSerialDebug(float temp, float humidity, int soil, int light,
                          const String& actuatorStatus) {
        Serial.println("========== GREENHOUSE STATUS ==========");

        Serial.print("TEMP:  "); Serial.print(temp, 1); Serial.print(" C  [");
        if      (temp > TEMP_HIGH_THRESHOLD) Serial.print("ABOVE");
        else if (temp < TEMP_LOW_THRESHOLD)  Serial.print("BELOW");
        else                                 Serial.print("WITHIN");
        Serial.println(" range]");

        Serial.print("HUM:   "); Serial.print(humidity, 1); Serial.print(" %   [");
        if      (humidity > HUMIDITY_HIGH_THRESHOLD) Serial.print("ABOVE");
        else if (humidity < HUMIDITY_LOW_THRESHOLD)  Serial.print("BELOW");
        else                                         Serial.print("WITHIN");
        Serial.println(" range]");

        Serial.print("SOIL:  "); Serial.print(soil); Serial.print(" raw  [");
        if      (soil > SOIL_WET_THRESHOLD)  Serial.print("ABOVE");
        else if (soil < SOIL_DRY_THRESHOLD)  Serial.print("BELOW");
        else                                 Serial.print("WITHIN");
        Serial.println(" range]");

        Serial.print("LIGHT: "); Serial.print(light); Serial.print(" raw  [");
        if (light < LIGHT_LOW_THRESHOLD) Serial.print("BELOW");
        else                             Serial.print("WITHIN");
        Serial.println(" range]");

        Serial.println(actuatorStatus);
        Serial.print("LOG: "); Serial.print(_count);
        Serial.print("/"); Serial.print(MAX_LOG_ENTRIES);
        Serial.println(" entries stored");
        Serial.println("=======================================");
    }
};

#endif // DATA_LOGGER_H
