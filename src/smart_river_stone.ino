/*
   ============================================================
                  SMART RIVER STONE
              ESP32 ALL-SENSOR FIRMWARE
                [WITH LIVE WEB DASHBOARD]
   ============================================================

   Board       : ESP32 DevKit V1 (confirm exact variant)
   Framework   : Arduino
   Serial      : 115200 baud
*/

#include <Arduino.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <math.h>
#include "secrets.h"  // Copy secrets.h.example to secrets.h and enter local Wi-Fi credentials.

// Wi-Fi and embedded web server libraries
#include <WiFi.h>
#include <WebServer.h>

// ============================================================
//                    WEB SERVER CONFIGURATION
// ============================================================
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;

WebServer server(80);

// ============================================================
//                    PIN CONFIGURATION
// ============================================================

// DS18B20
const uint8_t TEMP_PIN = 4;

// ADC1 pins
const uint8_t PH_PIN         = 34;
const uint8_t TURBIDITY_PIN  = 35;
const uint8_t WATER_LEVEL_PIN = 32;

// MPU6050 I2C
const uint8_t MPU_SDA  = 21;
const uint8_t MPU_SCL  = 22;
const uint8_t MPU_ADDR = 0x68;


// ============================================================
//                    PH CALIBRATION
// ============================================================
const float PH7_VOLTAGE = 1.840f;
const float PH7_VALUE   = 7.00f;

const float PH8_75_VOLTAGE = 2.040f;
const float PH8_75_VALUE   = 8.75f;

// ============================================================
//                 TURBIDITY CALIBRATION
// ============================================================
const float TURBIDITY_CLEAR_ADC = 2337.0f;
const float TURBIDITY_CLOUDY_ADC = 1804.0f;

const float TURBIDITY_CLEAR_THRESHOLD = (TURBIDITY_CLEAR_ADC + TURBIDITY_CLOUDY_ADC) / 2.0f;
const float TURBIDITY_VERY_CLOUDY_THRESHOLD = 1200.0f;
const float TURBIDITY_EXTREMELY_CLOUDY_THRESHOLD = 700.0f;

// ============================================================
//                 WATER INGRESS CALIBRATION
// ============================================================
const int WATER_INGRESS_THRESHOLD = 1000;

// ============================================================
//                  MPU6050 CALIBRATION
// ============================================================
const float ACCEL_SCALE = 16384.0f;
const float GYRO_SCALE  = 131.0f;
const float HIT_THRESHOLD_G = 0.150f;
const float FLOW_SCALE_FACTOR = 1.0f;

// ============================================================
//                    TIMING CONFIGURATION
// ============================================================
const unsigned long SENSOR_INTERVAL_MS = 1000;
const unsigned long MPU_INTERVAL_MS    = 50;
const unsigned long HIT_DISPLAY_MS     = 1500;

// ============================================================
//                    ADC CONFIGURATION
// ============================================================
const int ADC_RESOLUTION = 12;
const int ADC_MAX_VALUE  = 4095;
const uint16_t PH_SAMPLES        = 50;
const uint16_t TURBIDITY_SAMPLES = 50;
const uint16_t WATER_SAMPLES     = 20;

// ============================================================
//                  DS18B20 OBJECT
// ============================================================
OneWire oneWire(TEMP_PIN);
DallasTemperature temperatureSensor(&oneWire);

// ============================================================
//                 MPU6050 REGISTERS
// ============================================================
const uint8_t REG_PWR_MGMT_1   = 0x6B;
const uint8_t REG_ACCEL_CONFIG = 0x1C;
const uint8_t REG_GYRO_CONFIG  = 0x1B;
const uint8_t REG_ACCEL_XOUT_H = 0x3B;
const uint8_t REG_WHO_AM_I     = 0x75;

// ============================================================
//                 SYSTEM STATE & SENSOR VALUES
// ============================================================
bool temperatureOK = false;
bool phOK          = false;
bool turbidityOK   = false;
bool waterOK       = false;
bool mpuOK         = false;

float temperatureC = NAN;
float phVoltage = NAN;
float phValue   = NAN;
float turbidityADC = NAN;
float turbidityVoltage = NAN;
int waterLevelADC = 0;

float accelX = 0, accelY = 0, accelZ = 0;
float gyroX = 0, gyroY = 0, gyroZ = 0;
float totalAcceleration = 0, accelerationChange = 0;
float tiltX = 0, tiltY = 0, flowIndex = 0;

float previousAccelX = 0, previousAccelY = 0, previousAccelZ = 0;
bool firstMPUReading = true;

unsigned long lastSensorRead = 0;
unsigned long lastMPURead    = 0;
unsigned long lastPrint      = 0;
unsigned long lastHitTime = 0;
bool hitDetected = false;

// ============================================================
//           HTML DASHBOARD PROGMEM [NEW]
// ============================================================
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Smart River Stone Live</title>
    <style>
        body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background-color: #f0f4f8; margin: 0; padding: 20px; color: #333; }
        h1 { text-align: center; color: #2c3e50; }
        .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(250px, 1fr)); gap: 20px; max-width: 1200px; margin: 0 auto; }
        .card { background: white; border-radius: 10px; padding: 20px; box-shadow: 0 4px 6px rgba(0,0,0,0.1); text-align: center; }
        .card h2 { margin-top: 0; color: #34495e; font-size: 1.2rem; }
        .value { font-size: 2.2rem; font-weight: bold; margin: 10px 0; }
        .unit { font-size: 1rem; color: #7f8c8d; font-weight: normal; }
        .status { font-size: 0.9rem; font-weight: bold; padding: 5px 10px; border-radius: 5px; display: inline-block; margin-top: 5px; }
        
        .temp-val { color: #e74c3c; }
        .ph-val { color: #8e44ad; }
        .turb-val { color: #d35400; }
        .water-val { color: #2980b9; }
        .mpu-val { color: #27ae60; }

        .stat-ok { background: #e8f8f5; color: #1abc9c; }
        .stat-warn { background: #fef9e7; color: #f1c40f; }
        .stat-err { background: #fdedec; color: #e74c3c; }
        
        .hit-warning { background: #e74c3c; color: white; animation: blink 0.5s infinite; }
        @keyframes blink { 50% { opacity: 0.5; } }
    </style>
</head>
<body>
    <h1>🌊 Smart River Stone Dashboard</h1>
    <div class="grid">
        <div class="card">
            <h2>Temperature</h2>
            <div class="value temp-val"><span id="temp">--</span><span class="unit">°C</span></div>
            <div class="status" id="tempStat">--</div>
        </div>
        <div class="card">
            <h2>pH Level</h2>
            <div class="value ph-val"><span id="ph">--</span></div>
            <div class="status" id="phStat">--</div>
        </div>
        <div class="card">
            <h2>Turbidity</h2>
            <div class="value turb-val"><span id="turb">--</span><span class="unit"> ADC</span></div>
            <div class="status" id="turbStat">--</div>
        </div>
        <div class="card">
            <h2>Water Ingress</h2>
            <div class="value water-val"><span id="water">--</span><span class="unit"> ADC</span></div>
            <div class="status" id="waterStat">--</div>
        </div>
        <div class="card">
            <h2>Motion / Tilt</h2>
            <div class="value mpu-val"><span id="accel">--</span><span class="unit"> g</span></div>
            <div style="font-size: 0.9rem; color: #7f8c8d; margin-bottom:10px;">
                Tilt X: <span id="tiltX">--</span>° | Tilt Y: <span id="tiltY">--</span>°<br>
                Flow Index: <span id="flow">--</span>
            </div>
            <div class="status" id="mpuStat">--</div>
        </div>
    </div>

    <script>
        function updateClass(el, stat, errCond, warnCond) {
            el.innerText = stat;
            el.className = 'status';
            if (errCond) el.classList.add('stat-err');
            else if (warnCond) el.classList.add('stat-warn');
            else el.classList.add('stat-ok');
        }

        function fetchData() {
            fetch('/api/data', { cache: 'no-store' })
                .then(response => {
                    if (!response.ok) throw new Error(`HTTP ${response.status}`);
                    return response.json();
                })
                .then(d => {
                    // Temperature
                    document.getElementById('temp').innerText = d.temp === -999 ? 'ERR' : d.temp.toFixed(1);
                    updateClass(document.getElementById('tempStat'), d.tempStatus, d.temp === -999 || d.tempStatus.includes('HIGH') || d.tempStatus.includes('LOW'), false);
                    
                    // pH
                    document.getElementById('ph').innerText = d.ph === -999 ? 'ERR' : d.ph.toFixed(2);
                    updateClass(document.getElementById('phStat'), d.phStatus, d.ph === -999, d.phStatus !== 'NEUTRAL');
                    
                    // Turbidity
                    document.getElementById('turb').innerText = d.turbidity === -999 ? 'ERR' : Math.round(d.turbidity);
                    updateClass(document.getElementById('turbStat'), d.turbStatus, d.turbidity === -999 || d.turbStatus.includes('EXTREMELY'), d.turbStatus.includes('CLOUDY'));
                    
                    // Water Ingress
                    document.getElementById('water').innerText = Math.round(d.waterADC);
                    let wStat = document.getElementById('waterStat');
                    wStat.innerText = d.waterStatus;
                    wStat.className = 'status ' + (d.waterStatus.includes('INGRESS') ? 'stat-err' : 'stat-ok');
                    
                    // MPU
                    document.getElementById('accel').innerText = d.accel === -999 ? 'ERR' : d.accel.toFixed(2);
                    document.getElementById('tiltX').innerText = d.tiltX === -999 ? '--' : Math.round(d.tiltX);
                    document.getElementById('tiltY').innerText = d.tiltY === -999 ? '--' : Math.round(d.tiltY);
                    document.getElementById('flow').innerText = d.flow === -999 ? '--' : d.flow.toFixed(3);
                    
                    let mStat = document.getElementById('mpuStat');
                    if(d.accel === -999) { 
                        mStat.innerText = "SENSOR ERROR"; 
                        mStat.className = 'status stat-err'; 
                    } else if(d.hit) { 
                        mStat.innerText = "⚠️ IMPACT DETECTED!"; 
                        mStat.className = 'status hit-warning'; 
                    } else { 
                        mStat.innerText = "Stable"; 
                        mStat.className = 'status stat-ok'; 
                    }
                })
                .catch(error => {
                    console.error('Dashboard data request failed:', error);
                    document.querySelectorAll('.status').forEach(el => {
                        el.innerText = 'CONNECTION ERROR';
                        el.className = 'status stat-err';
                    });
                });
        }
        setInterval(fetchData, 1000);
        fetchData();
    </script>
</body>
</html>
)rawliteral";


// ============================================================
//                 ADC AVERAGING FUNCTION
// ============================================================
float readAverageADC(uint8_t pin, uint16_t samples) {
    uint64_t total = 0;
    for (uint16_t i = 0; i < samples; i++) { total += analogRead(pin); }
    return (float)total / (float)samples;
}

float readAverageVoltage(uint8_t pin, uint16_t samples) {
    uint64_t totalmV = 0;
    for (uint16_t i = 0; i < samples; i++) { totalmV += analogReadMilliVolts(pin); }
    return ((float)totalmV / (float)samples) / 1000.0f;
}

// ============================================================
//                   MPU FUNCTIONS
// ============================================================
bool mpuWriteRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(reg);
    Wire.write(value);
    return (Wire.endTransmission() == 0);
}

uint8_t mpuReadRegister(uint8_t reg) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return 0xFF;
    if (Wire.requestFrom(MPU_ADDR, (uint8_t)1, (uint8_t)true) != 1) return 0xFF;
    return Wire.read();
}

bool initializeMPU() {
    uint8_t whoAmI = mpuReadRegister(REG_WHO_AM_I);
    Serial.print("MPU6050 WHO_AM_I: 0x");
    if (whoAmI < 0x10) Serial.print("0");
    Serial.println(whoAmI, HEX);
    if (whoAmI != 0x68) {
        Serial.println("ERROR: MPU6050 not detected.");
        return false;
    }
    if (!mpuWriteRegister(REG_PWR_MGMT_1, 0x00)) return false;
    delay(10);
    if (!mpuWriteRegister(REG_ACCEL_CONFIG, 0x00)) return false;
    if (!mpuWriteRegister(REG_GYRO_CONFIG, 0x00)) return false;
    Serial.println("MPU6050: OK");
    return true;
}

bool readMPUData(int16_t &ax, int16_t &ay, int16_t &az, int16_t &gx, int16_t &gy, int16_t &gz) {
    Wire.beginTransmission(MPU_ADDR);
    Wire.write(REG_ACCEL_XOUT_H);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(MPU_ADDR, (uint8_t)14, (uint8_t)true) != 14) return false;
    ax = ((int16_t)Wire.read() << 8) | Wire.read();
    ay = ((int16_t)Wire.read() << 8) | Wire.read();
    az = ((int16_t)Wire.read() << 8) | Wire.read();
    Wire.read(); Wire.read();
    gx = ((int16_t)Wire.read() << 8) | Wire.read();
    gy = ((int16_t)Wire.read() << 8) | Wire.read();
    gz = ((int16_t)Wire.read() << 8) | Wire.read();
    return true;
}

void updateMPU() {
    int16_t axRaw, ayRaw, azRaw, gxRaw, gyRaw, gzRaw;
    if (!readMPUData(axRaw, ayRaw, azRaw, gxRaw, gyRaw, gzRaw)) {
        mpuOK = false;
        Serial.println("ERROR: MPU6050 read failed.");
        return;
    }
    mpuOK = true;
    accelX = (float)axRaw / ACCEL_SCALE;
    accelY = (float)ayRaw / ACCEL_SCALE;
    accelZ = (float)azRaw / ACCEL_SCALE;
    gyroX = (float)gxRaw / GYRO_SCALE;
    gyroY = (float)gyRaw / GYRO_SCALE;
    gyroZ = (float)gzRaw / GYRO_SCALE;

    totalAcceleration = sqrt(accelX * accelX + accelY * accelY + accelZ * accelZ);

    if (!firstMPUReading) {
        float dx = accelX - previousAccelX;
        float dy = accelY - previousAccelY;
        float dz = accelZ - previousAccelZ;
        accelerationChange = sqrt(dx * dx + dy * dy + dz * dz);
    } else {
        accelerationChange = 0;
        firstMPUReading = false;
    }

    previousAccelX = accelX;
    previousAccelY = accelY;
    previousAccelZ = accelZ;

    flowIndex = accelerationChange * FLOW_SCALE_FACTOR;
    tiltX = atan2(accelY, sqrt(accelX * accelX + accelZ * accelZ)) * 180.0f / PI;
    tiltY = atan2(-accelX, sqrt(accelY * accelY + accelZ * accelZ)) * 180.0f / PI;

    if (accelerationChange >= HIT_THRESHOLD_G) {
        hitDetected = true;
        lastHitTime = millis();
        Serial.println();
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.print("HIT DETECTED - MAGNITUDE: ");
        Serial.print(accelerationChange, 3);
        Serial.println(" g");
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.println();
    }
}

// ============================================================
//                  READ SENSORS & STATUS
// ============================================================
void updateTemperature() {
    temperatureSensor.requestTemperatures();
    float value = temperatureSensor.getTempCByIndex(0);
    if (value == DEVICE_DISCONNECTED_C) {
        temperatureOK = false;
        temperatureC = NAN;
        Serial.println("ERROR: DS18B20 not detected.");
    } else {
        temperatureOK = true;
        temperatureC = value;
    }
}

void updatePH() {
    phVoltage = readAverageVoltage(PH_PIN, PH_SAMPLES);
    float slope = (PH8_75_VALUE - PH7_VALUE) / (PH8_75_VOLTAGE - PH7_VOLTAGE);
    phValue = PH7_VALUE + slope * (phVoltage - PH7_VOLTAGE);
    if (phValue < 0.0f) phValue = 0.0f;
    if (phValue > 14.0f) phValue = 14.0f;
    phOK = true;
}

void updateTurbidity() {
    turbidityADC = readAverageADC(TURBIDITY_PIN, TURBIDITY_SAMPLES);
    turbidityVoltage = readAverageVoltage(TURBIDITY_PIN, TURBIDITY_SAMPLES);
    turbidityOK = true;
}

void updateWaterLevel() {
    waterLevelADC = (int)round(readAverageADC(WATER_LEVEL_PIN, WATER_SAMPLES));
    waterOK = true;
}

const char* getTurbidityStatus() {
    if (!turbidityOK) return "SENSOR ERROR";
    if (turbidityADC >= TURBIDITY_CLEAR_THRESHOLD) return "CLEAR";
    if (turbidityADC >= TURBIDITY_CLOUDY_ADC) return "CLOUDY";
    if (turbidityADC >= TURBIDITY_VERY_CLOUDY_THRESHOLD) return "VERY CLOUDY";
    return "EXTREMELY CLOUDY";
}

const char* getPHStatus() {
    if (!phOK) return "SENSOR ERROR";
    const float PH_NEUTRAL_TOLERANCE = 0.02f;
    if (fabs(phValue - 7.0f) <= PH_NEUTRAL_TOLERANCE) return "NEUTRAL";
    if (phValue > 7.0f) return "BASIC";
    return "ACIDIC";
}

const char* getTemperatureStatus() {
    if (!temperatureOK) return "SENSOR ERROR";
    if (temperatureC > 30.0f) return "HIGH TEMP";
    if (temperatureC < 20.0f) return "LOW TEMP";
    return "NORMAL";
}

bool waterIngressDetected() {
    return waterLevelADC >= WATER_INGRESS_THRESHOLD;
}

// ============================================================
//            WEB SERVER ROUTING [NEW]
// ============================================================
void handleRoot() {
    server.send(200, "text/html", index_html);
}

void handleData() {
    String json = "{";
    json += "\"temp\":" + String(temperatureOK ? temperatureC : -999) + ",";
    json += "\"tempStatus\":\"" + String(getTemperatureStatus()) + "\",";
    
    json += "\"ph\":" + String(phOK ? phValue : -999) + ",";
    json += "\"phStatus\":\"" + String(getPHStatus()) + "\",";
    
    json += "\"turbidity\":" + String(turbidityOK ? turbidityADC : -999) + ",";
    json += "\"turbStatus\":\"" + String(getTurbidityStatus()) + "\",";
    
    json += "\"waterADC\":" + String(waterLevelADC) + ",";
    json += "\"waterStatus\":\"" + String(waterIngressDetected() ? "INGRESS DETECTED" : "NO INGRESS") + "\",";
    
    json += "\"accel\":" + String(mpuOK ? totalAcceleration : -999) + ",";
    json += "\"tiltX\":" + String(mpuOK ? tiltX : -999) + ",";
    json += "\"tiltY\":" + String(mpuOK ? tiltY : -999) + ",";
    json += "\"flow\":" + String(mpuOK ? flowIndex : -999) + ",";
    
    // Impact warning only stays active in the JSON for HIT_DISPLAY_MS
    bool currentlyHit = (mpuOK && hitDetected && (millis() - lastHitTime < HIT_DISPLAY_MS));
    json += "\"hit\":" + String(currentlyHit ? "true" : "false");
    
    json += "}";
    
    server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate, max-age=0");
    server.send(200, "application/json", json);
}

// ============================================================
//                PRINT SYSTEM STATUS
// ============================================================
void printSystemStatus() {
    Serial.println();
    Serial.println("================================================");
    Serial.println("              SMART RIVER STONE");
    Serial.println("================================================");

    Serial.println("\n[TEMPERATURE]");
    if (temperatureOK) {
        Serial.print("Temperature : "); Serial.print(temperatureC, 2); Serial.println(" °C");
        Serial.print("Status      : "); Serial.println(getTemperatureStatus());
    } else { Serial.println("Temperature : SENSOR ERROR"); }

    Serial.println("\n[pH]");
    if (phOK) {
        Serial.print("Voltage     : "); Serial.print(phVoltage, 3); Serial.println(" V");
        Serial.print("pH          : "); Serial.println(phValue, 2);
        Serial.print("Status      : "); Serial.println(getPHStatus());
    } else { Serial.println("pH          : SENSOR ERROR"); }

    Serial.println("\n[TURBIDITY]");
    if (turbidityOK) {
        Serial.print("ADC         : "); Serial.println(turbidityADC, 1);
        Serial.print("Voltage     : "); Serial.print(turbidityVoltage, 3); Serial.println(" V");
        Serial.print("Status      : "); Serial.println(getTurbidityStatus());
    } else { Serial.println("Turbidity   : SENSOR ERROR"); }

    Serial.println("\n[WATER INGRESS]");
    Serial.print("ADC         : "); Serial.println(waterLevelADC);
    if (waterIngressDetected()) { Serial.println("!!! WATER INGRESS DETECTED !!!"); } 
    else { Serial.println("Status      : NO WATER INGRESS"); }

    Serial.println("\n[STONE MOTION / MPU6050]");
    if (mpuOK) {
        Serial.print("Accel X     : "); Serial.print(accelX, 3); Serial.println(" g");
        Serial.print("Accel Y     : "); Serial.print(accelY, 3); Serial.println(" g");
        Serial.print("Accel Z     : "); Serial.print(accelZ, 3); Serial.println(" g");
        Serial.print("Total Accel : "); Serial.print(totalAcceleration, 3); Serial.println(" g");
        Serial.print("Motion Δ    : "); Serial.print(accelerationChange, 4); Serial.println(" g");
        Serial.print("Flow Index  : "); Serial.println(flowIndex, 4);
        Serial.print("Tilt X      : "); Serial.print(tiltX, 1); Serial.println(" °");
        Serial.print("Tilt Y      : "); Serial.print(tiltY, 1); Serial.println(" °");
        Serial.print("Gyro X      : "); Serial.print(gyroX, 2); Serial.println(" °/s");
        Serial.print("Gyro Y      : "); Serial.print(gyroY, 2); Serial.println(" °/s");
        Serial.print("Gyro Z      : "); Serial.print(gyroZ, 2); Serial.println(" °/s");

        if (hitDetected && millis() - lastHitTime < HIT_DISPLAY_MS) {
            Serial.print("IMPACT      : HIT DETECTED (");
            Serial.print(accelerationChange, 3); Serial.println(" g)");
        } else { Serial.println("IMPACT      : NONE"); }
    } else { Serial.println("MPU6050     : SENSOR ERROR"); }

    Serial.println("\n[SENSOR HEALTH]");
    Serial.print("Temperature : "); Serial.println(temperatureOK ? "OK" : "ERROR");
    Serial.print("pH          : "); Serial.println(phOK ? "OK" : "ERROR");
    Serial.print("Turbidity   : "); Serial.println(turbidityOK ? "OK" : "ERROR");
    Serial.print("Water Level : "); Serial.println(waterOK ? "OK" : "ERROR");
    Serial.print("MPU6050     : "); Serial.println(mpuOK ? "OK" : "ERROR");
    Serial.println("================================================");
}


// ============================================================
//                         SETUP
// ============================================================
void setup()
{
    Serial.begin(115200);
    delay(500);

    Serial.println();
    Serial.println("================================================");
    Serial.println("          SMART RIVER STONE STARTING");
    Serial.println("================================================");

    // ADC setup
    analogReadResolution(ADC_RESOLUTION);
    analogSetPinAttenuation(PH_PIN, ADC_11db);
    analogSetPinAttenuation(TURBIDITY_PIN, ADC_11db);
    analogSetPinAttenuation(WATER_LEVEL_PIN, ADC_11db);

    pinMode(PH_PIN, INPUT);
    pinMode(TURBIDITY_PIN, INPUT);
    pinMode(WATER_LEVEL_PIN, INPUT);

    // DS18B20
    temperatureSensor.begin();
    if (temperatureSensor.getDeviceCount() > 0) {
        temperatureOK = true;
        Serial.print("DS18B20: OK - devices found: "); Serial.println(temperatureSensor.getDeviceCount());
    } else {
        temperatureOK = false;
        Serial.println("ERROR: DS18B20 not detected.");
    }

    // I2C / MPU6050
    Wire.begin(MPU_SDA, MPU_SCL);
    delay(50);
    mpuOK = initializeMPU();

    // Initial sensor values
    updateTemperature();
    updatePH();
    updateTurbidity();
    updateWaterLevel();

    // --------------------------------------------------------
    // Wi-Fi and Web Server Setup [NEW]
    // --------------------------------------------------------
    Serial.println("\n--- CONNECTING TO WIFI ---");
    Serial.print("SSID: ");
    Serial.println(ssid);
    
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
    
    int wifiAttempts = 0;
    while (WiFi.status() != WL_CONNECTED && wifiAttempts < 20) {
        delay(500);
        Serial.print(".");
        wifiAttempts++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nWiFi Connected!");
        Serial.print("=> VIEW DASHBOARD AT: http://");
        Serial.println(WiFi.localIP());
    } else {
        Serial.println("\nWiFi Connection Failed! (Sensors will still run offline)");
    }

    server.on("/", handleRoot);
    server.on("/api/data", handleData);
    server.begin();
    Serial.println("Web Server Started.");
    
    Serial.println("================================================");
    Serial.println("SMART RIVER STONE READY.");
    Serial.println("================================================");
}

// ============================================================
//                          LOOP
// ============================================================
void loop()
{
    // [NEW] Check for web browser requests
    server.handleClient();

    unsigned long now = millis();

    // MPU is read frequently (50ms)
    if (now - lastMPURead >= MPU_INTERVAL_MS) {
        lastMPURead = now;
        updateMPU();
    }

    // Slower sensors updated (1000ms)
    if (now - lastSensorRead >= SENSOR_INTERVAL_MS) {
        lastSensorRead = now;
        updateTemperature();
        updatePH();
        updateTurbidity();
        updateWaterLevel();
    }

    // Print dashboard (1000ms)
    if (now - lastPrint >= SENSOR_INTERVAL_MS) {
        lastPrint = now;
        printSystemStatus();
    }
}