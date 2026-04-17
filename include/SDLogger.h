#ifndef SD_LOGGER_H
#define SD_LOGGER_H

#include "Config.h"
#include <SD.h>
#include <SPI.h>

// Writes a CSV log to SD card so data survives power cycles.
// I create a new file per day of uptime and roll over automatically.

class SDLogger {
private:
    bool          _ready;
    String        _filename;
    unsigned long _dayStartMs;
    int           _dayCount;

public:
    SDLogger()
        : _ready(false), _filename(""),
          _dayStartMs(0), _dayCount(0) {}

    bool begin() {
        Serial.print("[SD] Initialising on CS pin ");
        Serial.print(PIN_SD_CS); Serial.print("... ");

        if (!SD.begin(PIN_SD_CS)) {
            Serial.println("FAILED");
            _ready = false;
            return false;
        }

        Serial.println("OK");
        uint64_t sizeMB = SD.cardSize() / (1024 * 1024);
        Serial.print("[SD] Card size: ");
        Serial.print((unsigned long)sizeMB);
        Serial.println(" MB");

        _ready      = true;
        _dayStartMs = millis();
        _dayCount   = 1;
        _filename   = buildFilename();
        writeHeader(_filename);
        return true;
    }

    bool logEntry(unsigned long ts, float temp, float humidity,
                  int soil, int light,
                  bool fan, bool pump, bool growLight,
                  const char* mode) {
        if (!_ready) return false;

        // Roll over to a new file after 24h
        if (millis() - _dayStartMs >= 86400000UL) {
            _dayCount++;
            _dayStartMs = millis();
            _filename   = buildFilename();
            writeHeader(_filename);
        }

        File f = SD.open(_filename, FILE_APPEND);
        if (!f) { Serial.println("[SD] Could not open file"); return false; }

        f.print(ts);               f.print(",");
        f.print(temp, 2);         f.print(",");
        f.print(humidity, 2);     f.print(",");
        f.print(soil);            f.print(",");
        f.print(light);           f.print(",");
        f.print(fan  ? 1 : 0);   f.print(",");
        f.print(pump ? 1 : 0);   f.print(",");
        f.print(growLight ? 1 : 0); f.print(",");
        f.println(mode);
        f.close();
        return true;
    }

    const String& getCurrentFilename() const { return _filename; }
    bool isInitialised() const { return _ready; }

    unsigned long getFileSize() {
        if (!_ready) return 0;
        File f = SD.open(_filename, FILE_READ);
        if (!f) return 0;
        unsigned long sz = f.size();
        f.close();
        return sz;
    }

    String getRecentEntries(int count) {
        if (!_ready) return "SD not available";
        File f = SD.open(_filename, FILE_READ);
        if (!f) return "Could not open log file";

        String lines[50];
        if (count > 50) count = 50;
        int idx = 0, total = 0;

        while (f.available()) {
            String line = f.readStringUntil('\n');
            line.trim();
            if (line.length() > 0 && total > 0) {
                lines[idx % count] = line;
                idx++;
            }
            total++;
        }
        f.close();

        String result = "";
        int start = (idx >= count) ? idx - count : 0;
        for (int i = start; i < idx; i++) result += lines[i % count] + "\n";
        return result;
    }

private:
    String buildFilename() {
        String name = "/greenhouse_day";
        if (_dayCount < 10) name += "0";
        name += String(_dayCount) + ".csv";
        Serial.print("[SD] Log file: "); Serial.println(name);
        return name;
    }

    void writeHeader(const String& fname) {
        if (SD.exists(fname)) return;
        File f = SD.open(fname, FILE_WRITE);
        if (!f) return;
        f.println("uptime_ms,temperature_c,humidity_pct,soil_moisture,light_level,fan_on,pump_on,growlight_on,mode");
        f.close();
    }
};

#endif // SD_LOGGER_H
