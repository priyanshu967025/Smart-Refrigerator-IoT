# Smart Refrigerator Monitoring System 🌡️🧊

An Internet of Things (IoT) based embedded platform built on the ESP32 microcontroller that continuously monitors internal temperature, relative humidity, door status, and gas concentration levels inside a refrigerator compartment.

## 🚀 Features

* **Real-time Monitoring:** Tracks Temperature, Humidity, Door Status (via LDR), and Gas Levels.
* **Three-Tier Alert System:** Evaluates data using an edge-processing logic engine, scaling alerts from NORMAL to WARNING, to CRITICAL.
* **Smart Anomaly Detection:** Rule-based algorithm tracks threshold crossovers within a 10-minute rolling window, capable of predicting compressor fatigue and seal degradations.
* **Dual-Protocol Cloud Telemetry:** Connects seamlessly to ThingSpeak using MQTT with an automatic HTTP GET fallback option for maximum reliability.
* **IFTTT Notifications:** Sends automated emails and SMS on CRITICAL alerts, employing a 5-minute cooldown to prevent notification flooding. 
* **Custom Web Dashboard:** Fetches data via the ThingSpeak REST API to display interactive gauges, trend charts, and real-time anomaly scores.

## 📁 Repository Structure

```text
📂 SmartRefrigeratorRepo/
├── 📂 assets/              # Images for Documentation (Architecture, Dashboard)
├── 📂 dashboard/           # Single-page HTML/JS Web Dashboard code
├── 📂 docs/                # Academic Report (PDF) & Presentation (PPTX)
├── 📂 firmware/            # ESP32 Source Code (sketch.ino) + Wokwi config
└── 📄 README.md            # Project Overview
```

## 🏗️ System Architecture

![System Architecture](assets/system_architecture.png)

## 🖥️ Web Dashboard View

![Dashboard View](assets/dashboard_normal.png)

## 🛠️ Hardware Requirements

* ESP32 DevKit V1
* DHT22 Sensor (Temperature & Humidity)
* LDR (Door detection)
* 10k Potentiometer (Gas sensor emulation for Wokwi)
* LCD 16x2 with I2C Module
* LEDs (Red, Yellow, Green) & Resistors
* Passive Buzzer

## 📜 How to setup Wokwi Simulation

1. Open [Wokwi](https://wokwi.com/).
2. Create a new ESP32 project.
3. Replace the `sketch.ino`, `diagram.json`, and `libraries.txt` files with the ones in the `firmware/` folder of this repository.
4. Add your standard WiFi credentials or use the Wokwi-GUEST simulator network.
5. Create a ThingSpeak channel and an IFTTT Maker Webhook and paste your specific keys into the code.
6. Click **Run Simulator**.

## 👨‍🎓 Academic Documentation

Prepared as part of the CS-744 Internet of Things program (Dual Degree) at NIT Hamirpur. See the **`docs/`** directory for the comprehensive 13-page IEEE-format Project Report and Presentation Slides.

---
**Author:** Priyanshu Mishra (22DCS017)
