//Muhammad Awais - 1098966 
//Smart Greenhouse Environment Controller
// Features:
//   A — sensor reads + relay control
//   B — RAM circular buffer log + serial debug
//   C — LCD display with multiple screens
//   D — mode button + automatic night mode
//   E — user-editable thresholds via two buttons
//   F — SD card CSV logging + Wi-Fi dashboard

#include <Arduino.h>
#include <esp_task_wdt.h>
#include "Config.h"
#include "TempHumiditySensor.h"
#include "AnalogSensor.h"
#include "ActuatorManager.h"
#include "DataLogger.h"
#include "DisplayManager.h"
#include "ModeManager.h"
#include "ThresholdEditor.h"
#include "SDLogger.h"
#include "WebDashboard.h"

// Subsystem instances
TempHumiditySensor  dht;
AnalogSensor        soilSensor(PIN_SOIL, "SoilMoisture", "raw");
AnalogSensor        ldrSensor(PIN_LDR, "LDR", "raw", true);  // inverted: high raw = dark
ActuatorManager     actuators;
DataLogger          dataLogger;
DisplayManager      display;
ModeManager         modeManager;
ThresholdEditor     thresholds;
SDLogger            sdLogger;
WebDashboard        dashboard;

// Timing for the cyclic executive
unsigned long tLastSensor  = 0;
unsigned long tLastSerial  = 0;
unsigned long tLastRAMLog  = 0;
unsigned long tLastDisplay = 0;
unsigned long tLastSD      = 0;

// Current readings
float curTemp     = 0.0f;
float curHumidity = 0.0f;
int   curSoil     = 0;
int   curLight    = 0;
bool  readingsOk  = false;

// Long press state for edit mode entry/exit
bool          modeBtnDown    = false;
unsigned long modeBtnDownAt  = 0;
bool          longPressDone  = false;

// ================================================================
// setup
// ================================================================
void setup() {
    Serial.begin(115200);
    esp_task_wdt_deinit();  // I disabled the task WDT — the LCD I2C writes block
    disableCore1WDT();      // too long when Wi-Fi is active and it trips
    delay(1000);

    Serial.println();
    Serial.println("============================================");
    Serial.println(" Smart Greenhouse Controller");
    Serial.println(" Features: A B C D E F");
    Serial.println("============================================");

    dht.begin();
    soilSensor.begin();
    ldrSensor.begin();
    actuators.begin();
    display.begin();
    modeManager.begin();
    thresholds.begin();
    Serial.println("[INIT] Core subsystems ready");

    if (sdLogger.begin()) {
        Serial.println("[INIT] SD logging active");
    } else {
        Serial.println("[INIT] No SD card — RAM logging only");
    }

    dashboard.setLogger(&dataLogger);
    if (dashboard.begin(WIFI_SSID, WIFI_PASSWORD)) {
        Serial.print("[INIT] Dashboard: http://");
        Serial.println(dashboard.getIPAddress());
    } else {
        Serial.println("[INIT] No Wi-Fi — running locally");
    }

    Serial.println("[INIT] Running. MODE=cycle/edit, ADJ=increment");
    Serial.println("============================================");
}

// ================================================================
// handleEditScreen — called from loop when in EDIT mode
// ================================================================
void handleEditScreen() {
    unsigned long now = millis();
    thresholds.updateAdjustButton(now);

    display.setScreen(thresholds.getEditScreenIndex() == 0
        ? Screen::EDIT_TEMP
        : Screen::EDIT_HUMIDITY);

    display.setEditValues(
        thresholds.getEditTempHigh(), thresholds.getEditTempLow(),
        thresholds.getEditHumHigh(),  thresholds.getEditHumLow()
    );
    display.setCursorPos(thresholds.getEditCursorPos());
}

// ================================================================
// handleLongPress — entry and exit from edit mode
// ================================================================
void handleLongPress(unsigned long now) {
    bool pressed = (digitalRead(PIN_BTN_MODE) == LOW);

    if (pressed) {
        if (!modeBtnDown) {
            modeBtnDown   = true;
            modeBtnDownAt = now;
            longPressDone = false;
        }
        if (!longPressDone && (now - modeBtnDownAt) >= LONG_PRESS_MS) {
            longPressDone = true;
            if (modeManager.getCurrentMode() == SystemMode::EDIT) {
                thresholds.confirmEdits();
                modeManager.exitEditMode();
            } else if (modeManager.getCurrentMode() != SystemMode::NIGHT) {
                modeManager.enterEditMode();
                thresholds.startEditing();
            }
        }
    } else {
        if (modeBtnDown && !longPressDone) {
            if (modeManager.getCurrentMode() == SystemMode::EDIT)
                thresholds.nextField();
        }
        modeBtnDown   = false;
        longPressDone = false;
    }
}

// ================================================================
// refreshDisplay — maps system state to the LCD
// ================================================================
void refreshDisplay() {
    SystemMode mode = modeManager.getCurrentMode();

    if (mode == SystemMode::EDIT) {
        handleEditScreen();
        display.draw();
        return;
    }

    display.setLiveReadings(curTemp, curHumidity, curSoil, curLight);
    display.setMinMax(
        dataLogger.getMinTemp(), dataLogger.getMaxTemp(),
        dataLogger.getMinHumidity(), dataLogger.getMaxHumidity()
    );

    const RelayState& rs = actuators.getState();
    display.setActuatorStatus(rs.fanOn, rs.pumpOn, rs.growLightOn);
    display.setModeInfo(modeManager.getModeName(),
                        modeManager.getDayNight().getDurationString());

    switch (mode) {
        case SystemMode::MONITOR:  display.setScreen(Screen::LIVE_READINGS); break;
        case SystemMode::LOG_VIEW: display.setScreen(Screen::MIN_MAX);       break;
        case SystemMode::ALERT:    display.setScreen(Screen::LIVE_READINGS); break;
        case SystemMode::NIGHT:    display.setScreen(Screen::MODE_STATUS);   break;
        default:                   display.setScreen(Screen::LIVE_READINGS); break;
    }

    display.draw();
}

// ================================================================
// pushToDashboard — assembles the snapshot and hands it to the server
// ================================================================
void pushToDashboard() {
    if (!dashboard.isConnected()) return;

    const RelayState& rs = actuators.getState();

    SensorSnapshot snap;
    snap.temperature   = curTemp;
    snap.humidity      = curHumidity;
    snap.soilMoisture  = curSoil;
    snap.lightLevel    = curLight;
    snap.fanOn         = rs.fanOn;
    snap.pumpOn        = rs.pumpOn;
    snap.growLightOn   = rs.growLightOn;
    snap.systemOk      = rs.systemOk;
    snap.mode          = modeManager.getModeName();
    snap.tempHighThresh= thresholds.getTempHigh();
    snap.tempLowThresh = thresholds.getTempLow();
    snap.humHighThresh = thresholds.getHumHigh();
    snap.humLowThresh  = thresholds.getHumLow();
    snap.logEntries    = dataLogger.getCount();
    snap.uptimeMs      = millis();
    snap.sdAvailable   = sdLogger.isInitialised();
    snap.sdFileSize    = sdLogger.getFileSize();

    dashboard.pushData(snap);
}

// ================================================================
// loop
// ================================================================
void loop() {
    unsigned long now = millis();

    dashboard.handleClient();
    handleLongPress(now);
    modeManager.update(curLight, now);

    // Read sensors every 2s
    if (now - tLastSensor >= SENSOR_READ_INTERVAL_MS) {
        tLastSensor = now;

        SensorReading tr = dht.read();
        SensorReading hr = dht.readHumidity();
        SensorReading sr = soilSensor.read();
        SensorReading lr = ldrSensor.read();

        if (tr.valid) {
            curTemp     = tr.value;
            curHumidity = hr.value;
            readingsOk  = true;
        }
        curSoil  = static_cast<int>(sr.value);
        curLight = static_cast<int>(lr.value);

        if (readingsOk) {
            actuators.update(curTemp, curHumidity, curSoil, curLight,
                             thresholds.getTempHigh(),
                             thresholds.getHumLow());
        }

        pushToDashboard();
    }

    // Serial debug every 5s
    if (now - tLastSerial >= SERIAL_LOG_INTERVAL_MS) {
        tLastSerial = now;
        if (readingsOk) {
            dataLogger.printSerialDebug(curTemp, curHumidity, curSoil, curLight,
                                        actuators.getStatusString());
            Serial.print("[INFO] Mode: "); Serial.print(modeManager.getModeName());
            Serial.print(" | Night: "); Serial.println(modeManager.isNight() ? "YES" : "NO");
            Serial.print("[INFO] Thresholds — Temp: ");
            Serial.print(thresholds.getTempLow(), 1); Serial.print("-");
            Serial.print(thresholds.getTempHigh(), 1);
            Serial.print("C  Hum: ");
            Serial.print(thresholds.getHumLow(), 1); Serial.print("-");
            Serial.print(thresholds.getHumHigh(), 1); Serial.println("%");

            if (dashboard.isConnected()) {
                Serial.print("[WIFI] http://"); Serial.println(dashboard.getIPAddress());
            }
            if (sdLogger.isInitialised()) {
                Serial.print("[SD] "); Serial.print(sdLogger.getCurrentFilename());
                Serial.print(" ("); Serial.print(sdLogger.getFileSize());
                Serial.println(" bytes)");
            }
        } else {
            Serial.println("[WARN] Waiting for valid sensor data...");
        }
    }

    // RAM log entry every 1 minute
    if (now - tLastRAMLog >= DATA_LOG_INTERVAL_MS) {
        tLastRAMLog = now;
        if (readingsOk) {
            const RelayState& rs = actuators.getState();
            dataLogger.addEntry(curTemp, curHumidity, curSoil, curLight,
                                rs.fanOn, rs.pumpOn, rs.growLightOn);
            Serial.print("[LOG] RAM entry #"); Serial.println(dataLogger.getCount());
        }
    }

    // SD card entry every 1 minute
    if (now - tLastSD >= SD_LOG_INTERVAL_MS) {
        tLastSD = now;
        if (readingsOk && sdLogger.isInitialised()) {
            const RelayState& rs = actuators.getState();
            bool ok = sdLogger.logEntry(now, curTemp, curHumidity, curSoil, curLight,
                                        rs.fanOn, rs.pumpOn, rs.growLightOn,
                                        modeManager.getModeName());
            if (ok) Serial.println("[SD] Entry written");
        }
    }

    // LCD refresh every 2s
    if (now - tLastDisplay >= DISPLAY_UPDATE_INTERVAL_MS) {
        tLastDisplay = now;
        refreshDisplay();
    }

    yield();
}
