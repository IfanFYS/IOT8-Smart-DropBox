# Smart Drop-Box (Secure Package Receiver)

**Final Project - Group 8**

---

## Introduction

### 1.1 Problem Statement
The rapid growth of e-commerce has increased logistics volume, but also the risk of package theft (porch piracy) when recipients are not home. Conventional solutions like hiding keys or leaving packages with neighbors are often insecure or impractical.

### 1.2 Proposed Solution
We developed "Smart Drop-Box," a system controlled via WiFi and MQTT protocols. The system ensures security and real-time responsiveness by implementing a **Real-Time Operating System (FreeRTOS)** on the ESP32. Key features include:
* **Secure Locking:** Solenoid lock mechanism controlled by a relay.
* **Dual Authentication:** Accessible via a physical Keypad (PIN) or remotely via the Blynk App.
* **Package Detection:** Ultrasonic sensor to detect if a package is inside.
* **Power Efficiency:** Implements *Deep Sleep* mode to save power, waking up only when the doorbell is pressed.

### 1.3 Team Members (Group 8)
* **Fathan Yazid Satriani** (2306250560) - Project Manager & System Architect
* **Adrian Dika Darmawan** (2306250711) - Hardware Engineer
* **Dimas Ananda Sutiardi** (2306250586) - Firmware Engineer (Logic & Security)
* **Ahmad Fariz Khairi** (2306211370) - Network & IoT Engineer

---

## Implementation

### 2.1 Hardware Design
The system is powered by a **12V DC Adapter**. To safely power both the 12V mechanical components and the 5V logic unit, the circuit is divided as follows:
* **12V Line:** Directly powers the **Solenoid Lock** through the Relay (COM port).
* **5V Line:** A **Step-Down Converter (LM2596)** regulates the 12V input down to 5V to power the **ESP32** (via VIN pin).

### 2.2 Pin Configuration
The following table outlines the wiring connections between the ESP32 and peripherals:

| Component | Component Pin | ESP32 Pin / Power | Description |
| :--- | :--- | :--- | :--- |
| **Relay (1 Channel)** | IN | **GPIO 4** | Active High/Low signal to trigger lock |
| | VCC / GND | 5V / GND | Relay Power |
| **Solenoid Lock** | (+) Wire | **Relay NO** | Normally Open (Fail-Secure) configuration |
| | (-) Wire | GND (12V Source) | Common Ground |
| **Keypad 4x4** | Rows (R1-R4) | **GPIO 13, 12, 14, 27** | Keypad Row Scanning |
| | Cols (C1-C4) | **GPIO 26, 25, 33, 32** | Keypad Column Reading |
| **Ultrasonic Sensor**| Trig | **GPIO 5** | Trigger Pulse |
| (HC-SR04) | Echo | **GPIO 18** | Echo Receiver |
| | VCC / GND | 5V / GND | Sensor Power |
| **Push Button** | Pin 1 | **GPIO 34** | **Wake-up Source** (RTC GPIO) for Deep Sleep |
| (Doorbell) | Pin 2 | 3.3V | Logic High when pressed |
| **Buzzer** | (+) | **GPIO 21** | Audio feedback |

### 2.3 Software Features
