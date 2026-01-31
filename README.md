# ESP32 Multi-Cloud IoT Firmware

ESP32 firmware connecting DHT11 sensor to **AWS IoT Core** or **Azure IoT Hub** with secure MQTT over TLS.

## Architecture

```
DHT11 Sensor → ESP32 (ESP-IDF) → AWS IoT Core / Azure IoT Hub (MQTT/TLS) → Cloud
```

## Features

- **Multi-Cloud**: Switch between AWS IoT Core and Azure IoT Hub via a single `#define`
- **Secure Communication**: X.509 certificates (AWS) or SAS token authentication (Azure)
- **Real-time Publishing**: Temperature & humidity readings every 5 seconds
- **Production Framework**: Built with ESP-IDF (Espressif's official framework)
- **Automatic Reconnection**: WiFi and MQTT connection management
- **SNTP Time Sync**: Accurate timestamps for SAS token generation

## Hardware

- ESP32 DevKit
- DHT11 temperature & humidity sensor (GPIO 4)

## Tech Stack

- **Framework**: ESP-IDF
- **Protocol**: MQTT over TLS (port 8883)
- **Cloud**: AWS IoT Core / Azure IoT Hub
- **Language**: C/C++

## Configuration

1. Copy `main/credentials.h.example` to `main/credentials.h`
2. Add your WiFi credentials
3. Set `CLOUD_PROVIDER` to `CLOUD_PROVIDER_AWS` or `CLOUD_PROVIDER_AZURE`

### AWS IoT Core

- Set `AWS_MQTT_BROKER` to your AWS IoT endpoint
- Place certificates in `main/certs/`:
  - `aws_root_ca.pem`
  - `device_cert.pem`
  - `device_key.pem`

### Azure IoT Hub

- Set `AZURE_IOT_HUB_HOST`, `AZURE_DEVICE_ID`, and `AZURE_DEVICE_KEY` from your device connection string
- The Azure root CA (DigiCert Global Root G2) is included in `main/certs/azure_root_ca.pem`

## Build & Flash

```bash
source ~/esp/v5.5.1/esp-idf/export.sh
idf.py build
idf.py -p /dev/cu.usbserial-XXXX flash monitor
```

## MQTT Topics

- **AWS**: `esp32/sensors`
- **Azure**: `devices/<device-id>/messages/events/`

Payload format:
```json
{
  "temperature": 25.5,
  "humidity": 60.2,
  "timestamp": 1234567890
}
```

## Project Structure

```
main/
├── main.cpp              # Application entry, FreeRTOS tasks, SNTP sync
├── mqtt_wrapper.cpp/h    # Multi-cloud MQTT client (AWS/Azure)
├── azure_sas_token.cpp/h # Azure SAS token generation (HMAC-SHA256)
├── wifi_manager.cpp/h    # WiFi connection management
├── sensor_reader.cpp/h   # DHT11 sensor interface
├── credentials.h         # WiFi & cloud provider config (gitignored)
└── certs/
    ├── aws_root_ca.pem   # Amazon Root CA
    ├── azure_root_ca.pem # DigiCert Global Root G2
    ├── device_cert.pem   # AWS device certificate
    └── device_key.pem    # AWS device private key
```

## Project Context

Part of learning path combining embedded systems with cloud IoT platforms. Demonstrates:
- Production ESP32 firmware development
- Multi-cloud IoT device provisioning
- Secure IoT communication patterns (X.509 and SAS token auth)

---

**Note**: This is a learning project exploring professional IoT development practices.
