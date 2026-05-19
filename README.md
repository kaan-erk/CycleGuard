# Cycle Guard

Cycle Guard is an advanced smart helmet system engineered to enhance cyclist safety through real-time telemetry and intelligent lighting. By utilizing an MPU6050 IMU sensor and integrated AI-driven logic, the helmet provides automated safety features to protect the rider in diverse traffic conditions.

## Key Features

* **Intelligent Lighting:** Automatic LED headlight controlled by an LDR (Light Dependent Resistor) for low-light conditions.
* **Smart Indicators:** Gesture-controlled turn signals that activate after a sustained tilt, featuring a 5-second auto-off cycle for hands-free navigation.
* **Adaptive Brake Light:** Accelerometer-based sensing that detects sudden deceleration and maintains illumination for an additional second to alert trailing vehicles.
* **Crash Detection:** Automatic SOS signal transmission via Bluetooth (HC-06) upon detecting high-G impacts.
* **Robust Firmware:** Non-blocking `millis()` based architecture ensuring the system remains responsive even during complex event handling.

## Technical Specifications

* **Microcontroller:** Arduino (Uno/Nano)
* **Sensor:** MPU6050 (3-Axis Accelerometer & Gyroscope)
* **Communication:** HC-06 Bluetooth Module (Serial Communication)
* **Connectivity:** SoftwareSerial (Pins 10/11)
* **Logic:** Custom C++ algorithm for motion and light sensing

## Installation

1. Connect the MPU6050 via I2C (SDA/SCL) and the HC-06 module via UART (Pins 10/11).
2. Install all LED indicators with their respective current-limiting resistors (220Ω-330Ω).
3. Upload the provided firmware to your Arduino board.
4. Ensure the helmet is held steady during the initial 2-second boot calibration sequence.

## Usage

* **Night Mode:** The green front LED activates automatically when ambient light falls below the calibrated threshold.
* **Signaling:** Tilt your head to the side for >1 second to trigger the 5-second automatic turn signal.
* **Safety:** In the event of a collision, the system transmits an `ALERT:CRASH` signal to your connected smartphone.

---

*Developed as part of the 42 Istanbul curriculum, integrating embedded systems design with real-world safety applications.*
