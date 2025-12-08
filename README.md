# Smart Drop-Box (Secure Package Receiver) 📦🔒

![Platform](https://img.shields.io/badge/ESP32-FreeRTOS-blue?style=for-the-badge&logo=espressif)
![IoT Platform](https://img.shields.io/badge/IoT_Platform-Blynk-green?style=for-the-badge&logo=blynk)
![Language](https://img.shields.io/badge/Language-C++-orange?style=for-the-badge&logo=cplusplus)

> **Final Project - IoT Practicum 2025**
> A smart, secure, and power-efficient package delivery system utilizing ESP32 Deep Sleep, FreeRTOS multitasking, and real-time monitoring via Blynk.

---

## 👥 Team Members (Group 8)

| Student ID | Name | Role |
| :--- | :--- | :--- |
| **2306250560** | **Fathan Yazid Satriani** | Project Manager & System Architect |
| **2306211370** | **Ahmad Fariz Khairi** | Hardware Engineer |
| **2306250586** | **Dimas Ananda Sutiardi** | Firmware Engineer (Logic & RTOS) |
| **2306250711** | **Adrian Dika Darmawan** | Network & IoT Platform Specialist |

---

## 📖 Project Overview

**Smart Drop-Box** is an IoT solution designed to address "porch piracy" (package theft) and ensure secure deliveries when homeowners are away. The system allows couriers to request access via a physical button, which wakes the device from a power-saving mode. Homeowners can generate a One-Time Password (OTP) via the **Blynk App**, which the courier enters on a keypad to unlock the box.

The firmware is built on **FreeRTOS** to manage critical tasks (security, networking, sensing) concurrently without blocking execution. It features an advanced power management strategy using **Deep Sleep** and **RTC Memory retention**, making it highly energy-efficient.

### Key Features
* **🔐 Secure Authentication:** 4x4 Keypad access with dynamic OTP set by the owner.
* **⚡ Ultra-Low Power:** Device sleeps when inactive; wakes up only via "Bell Button" interrupt.
* **📱 Remote Monitoring:** Real-time logs, lock control, and package status via Blynk Dashboard.
* **📦 Package Detection:** Ultrasonic sensor monitors package presence inside the box.
* **📟 User Feedback:** Interactive LCD 16x2 display and buzzer for courier guidance.
* **🧠 RTC Memory Retention:** Remembers OTP and Lock Status even during Deep Sleep.

---

## 🛠️ Module Implementation Checklist

This project successfully implements **8 out of 10** required IoT Practicum Modules:

| Module | Status | Implementation Details |
| :--- | :---: | :--- |
| **1. Intro to SMP & RTOS** | ✅ | Utilized ESP32 dual-core capabilities to run tasks in parallel. |
| **2. Task Management** | ✅ | Split workload into `TaskNetwork` (Core 1), `TaskSecurity` (Core 1), and `TaskSensor` (Core 0). |
| **3. Memory & Queue** | ✅ | Used `xQueueCreate` for inter-task logging and `RTC_DATA_ATTR` for variable retention during sleep. |
| **4. Synchronization** | ✅ | Implemented `xSemaphoreCreateMutex` to protect shared variables (`OTP`, `LockState`). |
| **5. Software Timer** | ✅ | Used `xTimerCreate` (`inactivityTimer`) to auto-sleep the device after 60s of idleness. |
| **6. Bluetooth & BLE** | ❌ | *Not used (Focused on WiFi/Blynk connectivity).* |
| **7. MQTT, HTTP, WiFi** | ✅ | Implemented WiFi Station mode with robust reconnection logic & Blynk Protocol. |
| **8. Power Management** | ✅ | Implemented **Deep Sleep** with `ext0_wakeup` (GPIO interrupt) for max efficiency. |
| **9. IoT Platform (Blynk)** | ✅ | Full dashboard integration: Virtual Pins for Logs (V0), Control (V1), OTP (V2-V4), & Status (V6). |
| **10. Mesh** | ❌ | *Not used (Single device architecture).* |

---

## 🔌 Hardware Configuration

The simulation and wiring diagram can be viewed here:
**[🔴 Live Simulation on Wokwi](https://wokwi.com/projects/449698938133671937)**

### Component List
* **ESP32 DevKit V1**
* **I2C LCD 16x2** (Display)
* **Keypad Membrane 4x4** (Input)
* **Solenoid Door Lock 12V** (Actuator - Simulated with LED)
* **HC-SR04 Ultrasonic Sensor** (Package Detection)
* **Push Button (Green)**: Bell / Wakeup
* **Push Button (Blue)**: Manual Lock
* **Active Buzzer**

### Pin Mapping
| Component | ESP32 GPIO | Description |
| :--- | :--- | :--- |
| **Solenoid Relay** | `GPIO 4` | Active High (Open) |
| **Wakeup Button** | `GPIO 23` | Input Pullup (Active Low) |
| **Lock Button** | `GPIO 2` | Input Pullup (Active Low) |
| **Buzzer** | `GPIO 19` | Alert Feedback |
| **Ultrasonic Trig** | `GPIO 5` | Trigger Pulse |
| **Ultrasonic Echo** | `GPIO 18` | Echo Receive |
| **LCD SDA** | `GPIO 21` | I2C Data |
| **LCD SCL** | `GPIO 22` | I2C Clock |
| **Keypad Rows** | `32, 33, 25, 26` | Matrix Rows |
| **Keypad Cols** | `27, 14, 12, 13` | Matrix Columns |

---

## 💻 Software Architecture (FreeRTOS)

The system is orchestrated using 3 main tasks:

1.  **`TaskNetwork` (Priority 1, Core 1):**
    * Handles WiFi connection (with timeout & auto-restart).
    * Connects to Blynk Cloud.
    * Processes the `logQueue` to send system logs to the Blynk Terminal.
    
2.  **`TaskSecurity` (Priority 2, Core 1):**
    * Scans the Keypad for OTP entry.
    * Controls the LCD display (UI) and Buzzer feedback.
    * Manages the Solenoid Lock logic and validates passwords against RTC Memory.
    * Detects "Lock Button" press to manually lock & sleep.

3.  **`TaskSensor` (Priority 1, Core 0):**
    * Reads HC-SR04 Ultrasonic sensor every 2 seconds.
    * Updates package status ("Present" / "Empty") to Blynk V6.
    * *Note: Runs on Core 0 to offload Core 1.*

---

## 📱 Blynk Dashboard Setup

To replicate the dashboard, configure your Datastreams as follows:

| Virtual Pin | Name | Data Type | Widget Suggestion |
| :--- | :--- | :--- | :--- |
| **V0** | `System Log` | String | Terminal |
| **V1** | `Lock Control` | Integer | Switch (0/1) |
| **V2** | `Current OTP` | String | Value Display |
| **V3** | `Generate OTP` | Integer | Button (Push) |
| **V4** | `Manual OTP Input` | String | Text Input |
| **V5** | `Sleep Timeout` | Integer | Slider (10-120) |
| **V6** | `Package Status` | String | Value Display / LED |

---

## 📷 Gallery & Documentation

### Wokwi Circuit Diagram

<a href="https://ibb.co.com/zy4Sz7P"><img src="https://i.ibb.co.com/GK5VqtC/Screenshot-2025-12-08-113941.png" alt="Screenshot-2025-12-08-113941" border="0"></a>

### Blynk Datastreams

<a href="https://ibb.co.com/bMnPzbG4"><img src="https://i.ibb.co.com/NdzsZTG0/Screenshot-2025-12-07-235637.png" alt="Screenshot-2025-12-07-235637" border="0"></a>

### Blynk Dashboard

<a href="https://ibb.co.com/8gdqj5W5"><img src="https://i.ibb.co.com/LdJmCtLt/Screenshot-2025-12-08-114037.png" alt="Screenshot-2025-12-08-114037" border="0"></a>

---

***Internet of Things Practicum - Odd Semester 2025***



