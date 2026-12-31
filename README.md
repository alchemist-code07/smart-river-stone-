# Smart River Stone

ESP32-based river-monitoring prototype with multiple sensors and a browser-based live dashboard hosted by the ESP32.

> **Project status:** Prototype firmware. Sensor calibration, environmental validation, enclosure waterproofing, and long-duration field testing must be completed before treating readings as certified water-quality measurements.

## Features implemented in this firmware

- Reads water temperature using a DS18B20 sensor.
- Reads pH probe conditioning-board output through an ESP32 ADC input and applies a two-point linear calibration.
- Reads turbidity sensor output through an ESP32 ADC input and classifies the raw ADC reading using project-specific thresholds.
- Reads the water-ingress sensor output through an ESP32 ADC input.
- Reads acceleration and gyroscope registers from an MPU6050 over I²C; calculates acceleration magnitude, change in acceleration, tilt angles, and a prototype motion/flow index.
- Hosts a local web dashboard and exposes live readings at `/api/data` over Wi-Fi.
- Prints sensor readings and basic sensor-health information to the serial monitor.

The “flow index” is a prototype metric derived from changes in acceleration. It is **not** a calibrated water-velocity measurement. Turbidity is currently displayed as an ADC-derived indication, not a standard NTU value. The water-ingress input is an ADC threshold indication, not a calibrated river-level measurement.

## Hardware and pin map

| Module | ESP32 connection | Firmware pin |
|---|---|---:|
| DS18B20 data | Digital GPIO | GPIO 4 |
| pH conditioning-board analog output | ADC1 | GPIO 34 |
| Turbidity analog output | ADC1 | GPIO 35 |
| Water-ingress sensor analog output | ADC1 | GPIO 32 |
| MPU6050 SDA | I²C SDA | GPIO 21 |
| MPU6050 SCL | I²C SCL | GPIO 22 |

The sketch expects the MPU6050 at I²C address `0x68`. Confirm the exact ESP32 board and sensor-module wiring before powering the system. Use appropriate voltage levels and common ground; do not connect a signal above the ESP32 input limits.

## Software requirements

- ESP32 Arduino framework (PlatformIO environment is included).
- `OneWire` library.
- `DallasTemperature` library.
- ESP32 Arduino core libraries: `WiFi`, `WebServer`, `Wire`.

## Configure Wi-Fi

1. Copy `src/secrets.h.example` to `src/secrets.h`.
2. Set `WIFI_SSID` and `WIFI_PASSWORD` in `src/secrets.h`.
3. `src/secrets.h` is ignored by Git and should never be committed.

## Build and upload with PlatformIO

```bash
pio run
pio run --target upload
pio device monitor
```

Select the correct serial port if PlatformIO does not detect it automatically.

After boot, the ESP32 attempts to connect to the configured Wi-Fi network. If connected, the serial monitor prints the board's local IP address. Open that address in a browser on the same network to view the dashboard.

The dashboard polls `/api/data` once per second.

## Calibration notes

Calibration constants are currently stored near the top of `src/smart_river_stone.ino`:

- pH calibration uses two voltage/reference-point pairs.
- Turbidity classes use raw ADC thresholds obtained during prototype testing.
- Water-ingress detection uses a raw ADC threshold.
- MPU6050 scale factors assume the configured default ±2 g accelerometer and ±250 °/s gyroscope ranges.

Recalibrate using suitable reference solutions and repeatable test conditions. ESP32 ADC readings vary with board, attenuation, supply, wiring, and sensor module. Do not assume the current constants transfer unchanged to another build.

## API response

`GET /api/data` returns a JSON object containing temperature, pH, turbidity ADC, water-ingress ADC/status, acceleration, tilt, motion/flow index, and a short-lived impact flag. A value of `-999` indicates an unavailable sensor value for fields that use the firmware's sentinel convention.

## Repository layout

```text
smart-river-stone/
├── src/
│   ├── smart_river_stone.ino
│   └── secrets.h.example
├── docs/
├── .gitignore
├── platformio.ini
└── README.md
```

## Known limitations to address

- ADC-derived pH, turbidity, and water-ingress values need proper calibration and sensor fault detection.
- The current firmware uses blocking DS18B20 conversion calls; non-blocking temperature sampling would improve loop responsiveness.
- Wi-Fi connection is attempted during startup; reconnect/backoff handling can be improved for unattended deployments.
- The motion-derived flow index is experimental and needs validation against a suitable reference before assigning physical units.
- The enclosure and sensor interfaces require field waterproofing and durability tests.

## Safety and deployment

This is an academic prototype, not a certified environmental monitoring instrument. Do not use it as the sole basis for public-health, flood, or regulatory decisions.
