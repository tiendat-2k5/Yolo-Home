# YOLO Home - IoT Smart Home System 🏠

A cloud-integrated smart home system project, combining image processing capabilities and peripheral device control through a distributed architecture.

## 🌟 System Overview

YOLO Home is an IoT solution comprising multiple nodes taking on specialized roles, communicating with each other via Adafruit IO. The highlight of this architecture is the implementation of the **"Pull" model** in Task Execution. Instead of being passively assigned sequential commands, the devices actively listen and "pull" their specific commands from the server to process, which helps prevent system bottlenecks and increases stability.

### Core Components (Hardware Nodes):
- **ESP32-S3 CAM Node:** Responsible for collecting image data.
- **YOLO:bit Node:** Acts as the central hub controlling sensors and actuators in the house.

---

## 🏗️ Data & Control Flow Architecture

The project optimizes network performance by strictly separating the Control Plane and Data Plane:

- **Control Plane (MQTT):** ESP32-S3 CAM and YOLO:bit use the MQTT protocol to connect with Adafruit IO to send/receive trigger signals with low latency.
- **Data Plane (HTTP POST):** When the ESP32-S3 receives a capture command via MQTT, it switches to act as an HTTP Client, packaging the image data and pushing (POSTing) it directly to the storage/processing server, which helps quickly free up RAM (Heap memory).

---

## 📂 Monorepo Structure

This repository contains the full source code for both microcontroller environments:

```text
YOLO-Home/
├── esp32cam-node/          # C/C++ Code for ESP32-S3 CAM (PlatformIO)
│   ├── include/            # Contains header files (.h)
│   ├── src/                # Contains main logic file (main.cpp)
│   └── platformio.ini      # PlatformIO environment configuration
│
├── yolobit-node/           # MicroPython Code for YOLO:bit (MicroPico)
│   ├── lib/                # External libraries (MQTT, Sensors...)
│   └── main.py             # Main execution script
│
└── README.md               # Project documentation
