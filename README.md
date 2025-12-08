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

# I. Introduction

### Background
The rapid growth of e-commerce has led to an increase in package deliveries, creating a new security challenge known as "porch piracy" (package theft). Packages left unattended are vulnerable to theft and weather damage. Conventional solutions like leaving keys or relying on neighbors are often insecure or impractical.

### Project Objective
**Smart Drop-Box** is an IoT solution designed to ensure secure deliveries when homeowners are away. The system allows couriers to request access via a physical button, which wakes the device from a power-saving mode. Homeowners can generate a One-Time Password (OTP) via the **Blynk App**, which the courier enters on a keypad to unlock the box.

### Key Features
* **🔐 Secure Authentication:** 4x4 Keypad access with dynamic OTP set by the owner.
* **⚡ Ultra-Low Power:** Device sleeps when inactive; wakes up only via "Bell Button" interrupt.
* **📱 Remote Monitoring:** Real-time logs, lock control, and package status via Blynk Dashboard.
* **📦 Package Detection:** Ultrasonic sensor monitors package presence inside the box.
* **📟 User Feedback:** Interactive LCD 16x2 display and buzzer for courier guidance.
* **🧠 RTC Memory Retention:** Remembers OTP and Lock Status even during Deep Sleep.

---

# II. Implementation

### 1. Hardware Design 🔌
The system is built using the **ESP32 DevKit V1** as the main controller. It integrates input peripherals (Keypad, Buttons) and output actuators (Solenoid Lock, LCD, Buzzer).

* **Simulation Link:** [🔴 Live Simulation on Wokwi](https://wokwi.com/projects/449698938133671937)
* **Pin Mapping:**

| Component | ESP32 GPIO | Description |
| :--- | :--- | :--- |
| **Solenoid Relay** | `GPIO 4` | Active High (Open) |
| **Wakeup Button** | `GPIO 23` | Input Pullup (Active Low) |
| **Lock Button** | `GPIO 2` | Input Pullup (Active Low) |
| **Buzzer** | `GPIO 19` | Alert Feedback |
| **Ultrasonic Trig** | `GPIO 5` | Sensor Trigger |
| **Ultrasonic Echo** | `GPIO 18` | Sensor Echo |
| **LCD I2C** | `GPIO 21 (SDA), 22 (SCL)` | Display Interface |
| **Keypad** | `32, 33, 25, 26` (Rows) | `27, 14, 12, 13` (Cols) |

### 2. Firmware Architecture (FreeRTOS) 💻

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

### 3. Module Checklist 🛠️

| Module | Status | Implementation Details |
| :--- | :---: | :--- |
| **1. Intro to SMP & RTOS** | ✅ | [cite_start]Utilized ESP32 dual-core capabilities[cite: 4]. |
| **2. Task Management** | ✅ | Split workload into Network, Security, and Sensor tasks. |
| **3. Memory & Queue** | ✅ | [cite_start]Used `xQueueCreate` for logging and `RTC_DATA_ATTR` for retention[cite: 10]. |
| **4. Synchronization** | ✅ | Implemented `xSemaphoreCreateMutex` for OTP safety. |
| **5. Software Timer** | ✅ | Used `xTimerCreate` for inactivity sleep timeout. |
| **6. Bluetooth & BLE** | ❌ | *Not used.* |
| **7. MQTT, HTTP, WIFI** | ✅ | [cite_start]Implemented WiFi Station and Blynk Protocol[cite: 6]. |
| **8. Power Management** | ✅ | [cite_start]Implemented **Deep Sleep** with `ext0_wakeup`[cite: 7]. |
| **9. IoT Platform (Blynk)** | ✅ | [cite_start]Full dashboard integration (Virtual Pins V0-V6)[cite: 8]. |
| **10. Mesh** | ❌ | *Not used.* |

## 4. Blynk Dashboard Setup 📱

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

# III. Testing and Evaluation

The system was tested using both Wokwi Simulation and physical hardware integration. The following test cases were executed to validate functionality:

### Test Case 1: Wake-Up Mechanism
* **Action:** System is in Deep Sleep (LCD Off). User presses the "Bell Button" (GPIO 23).
* **Expected Result:** LCD turns on ("Welcome Courier"), ESP32 connects to WiFi, and sends "System AWAKE" notification to Blynk.
* **Actual Result:** The system logic for Deep Sleep is implemented, but there are intermittent hardware issues where the ESP32 occasionally fails to wake up immediately or requires multiple presses/long presses.
* **Status:** ⚠️ **PARTIALLY PASSED (Known Issue)**
* **Note:** This instability is likely caused by hardware switch bouncing, electrical noise on the GPIO pin, or latency within the simulation environment. Further hardware debouncing (capacitor) or external pull-up adjustments are recommended for future improvements.

### Test Case 2: Authentication & Unlocking
* **Action:** Courier enters the correct OTP (default: `1234#`).
* **Expected Result:** Buzzer beeps twice, LCD shows "Access Granted", Solenoid Lock opens (LED ON), and Blynk V1 status updates to "OPEN".
* **Status:** ✅ **PASSED**

### Test Case 3: Incorrect OTP
* **Action:** Courier enters wrong OTP (e.g., `9999#`).
* **Expected Result:** Buzzer beeps 3 times, LCD shows "Access Denied", Solenoid remains locked.
* **Status:** ✅ **PASSED**

### Test Case 4: Manual Lock & Deep Sleep
* **Action:** Courier presses the "Lock Button" (GPIO 2).
* **Expected Result:** Solenoid locks immediately, LCD shows "Good Bye", and system enters Deep Sleep mode to save power.
* **Status:** ✅ **PASSED**

### Test Case 5: Package Detection
* **Action:** An object is placed < 30cm from the Ultrasonic Sensor.
* **Expected Result:** Blynk Virtual Pin V6 updates to "PAKET ADA" (Package Present).
* **Status:** ✅ **PASSED**

---

# IV. Conclusion

The **Smart Drop-Box** project successfully demonstrates the application of RTOS and IoT concepts to solve real-world security problems. By implementing **FreeRTOS**, the system achieves responsive multitasking between network communication and security logic.

The integration of **Deep Sleep** ensures energy efficiency, making the device practical for battery-powered deployment. However, during the evaluation, it was observed that the hardware wake-up mechanism (External Interrupt) requires further refinement to ensure 100% reliability and responsiveness. Despite this hardware-specific limitation, all critical software modules, cloud integration (Blynk), and security algorithms have been successfully implemented and verified.

---

# V. References

### Course Modules
1.  *Module 1 - Introduction to SMP with RTOS*
2.  *Module 2 - Task Management*
3.  *Module 3 - Memory Management & Queue*
4.  *Module 4 - Deadlock & Synchronization*
5.  *Module 5 - Software Timer*
6.  *Module 7 - MQTT, HTTP, WIFI*
7.  *Module 8 - Power Management*
8.  *Module 9 - IoT Platforms (Blynk)*

### Libraries Used
* **Blynk** by Volodymyr Shymanskyy (v1.3.2)
* **Keypad** by Mark Stanley & Alexander Brevig (v3.1.1)
* **LiquidCrystal I2C** by Frank de Brabander (v1.1.2)

### Documentation

#### **Wokwi Schematic**

<a href="https://ibb.co.com/zy4Sz7P"><img src="https://i.ibb.co.com/GK5VqtC/Screenshot-2025-12-08-113941.png" alt="Screenshot-2025-12-08-113941" border="0"></a>

#### **Blynk Datastreams**

<a href="https://ibb.co.com/bMnPzbG4"><img src="https://i.ibb.co.com/NdzsZTG0/Screenshot-2025-12-07-235637.png" alt="Screenshot-2025-12-07-235637" border="0"></a>

#### **Blynk Dashboard (PC)**

<a href="https://ibb.co.com/8gdqj5W5"><img src="https://i.ibb.co.com/LdJmCtLt/Screenshot-2025-12-08-114037.png" alt="Screenshot-2025-12-08-114037" border="0"></a>

#### **Blynk Dashboard (Mobile)**

<a href="https://ibb.co.com/7dP7g6rp"><img src="https://i.ibb.co.com/Q3Ls81YH/1d39df0e-b124-4c1a-bfb7-7a417379a067-1.jpg" alt="1d39df0e-b124-4c1a-bfb7-7a417379a067-1" border="0"></a><br /><a target='_blank' href='https://dedupelist.com/'>remove duplicate lines free</a><br />
---

***Internet of Things Practicum - Digital Laboratory DTE FTUI - Odd Semester 2025***



