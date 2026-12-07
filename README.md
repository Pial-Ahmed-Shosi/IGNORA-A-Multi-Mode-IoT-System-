<div align="center">

# ⚡ IGNORA

### *Igniting Safety, Sparking Play*

**A multi-mode IoT system on a single ESP32: Smart Home · Fire Safety · Rock-Paper-Scissors**

<p>
  <img alt="Board" src="https://img.shields.io/badge/board-ESP32-E7352C?logo=espressif&logoColor=white">
  <img alt="Framework" src="https://img.shields.io/badge/framework-Arduino-00979D?logo=arduino&logoColor=white">
  <img alt="Language" src="https://img.shields.io/badge/language-C%2B%2B-00599C?logo=cplusplus&logoColor=white">
  <img alt="Connectivity" src="https://img.shields.io/badge/connectivity-Wi--Fi%20·%20no%20cloud-2F7BEF">
  <img alt="Firmware" src="https://img.shields.io/badge/firmware-non--blocking%20millis()-6D28D9">
  <img alt="Course" src="https://img.shields.io/badge/CSE%20316-UAP-0E8C80">
</p>

<img src="ignora_overview.png" alt="IGNORA 3D system overview and GPIO map" width="900">

<sub>3D overview of IGNORA: the ten numbered modules match the pinout table below.</sub>

</div>

---

## 📖 Table of Contents

- [About](#-about)
- [Features](#-features)
- [System Architecture](#-system-architecture)
- [Hardware](#-hardware)
- [Pinout](#-pinout)
- [Wiring Notes](#-wiring-notes)
- [How Each Mode Works](#-how-each-mode-works)
- [Web Dashboard and HTTP API](#-web-dashboard-and-http-api)
- [Getting Started](#-getting-started)
- [Project Structure](#-project-structure)
- [Tuning Parameters](#-tuning-parameters)
- [Limitations and Safety Notice](#-limitations-and-safety-notice)
- [Future Work](#-future-work)
- [Team](#-team)

---

## 🎯 About

**IGNORA** is a laboratory prototype built for **CSE 316: Microprocessors and Microcontrollers Lab** at the Department of Computer Science and Engineering, University of Asia Pacific (UAP).

Most student projects do one thing. IGNORA puts **three different embedded systems on one low-cost ESP32**, switches between them from a phone, and keeps the web page responsive while sensors and servos are working. There is **no cloud service and no mobile app**: the ESP32 serves its own dashboard over your local Wi-Fi.

| Mode | What it does |
| :--- | :--- |
| 🏠 **Smart Home** | Control a light, a fan, a door and a window from the phone |
| 🔥 **Fire Safety** | Detect a flame, open the door and window, and sound an alarm |
| 🎮 **Game** | Play Rock-Paper-Scissors against a servo-driven carousel |

---

## ✨ Features

- **One board, three systems.** A central mode manager starts and stops each mode cleanly.
- **Phone-first dashboard.** Plain HTML, CSS and JavaScript served from the ESP32 itself; it refreshes by polling `/status` every 500 ms.
- **Non-blocking firmware.** All timing uses `millis()` instead of `delay()`, so the web page never freezes during a servo move or a game round.
- **State save and restore.** Leaving Smart Home mode saves the light, fan, door and window states and restores them when you come back.
- **False-alarm filtering.** The flame sensor is ignored for a 1 s warm-up, and a flame must persist for 100 ms before the alarm fires.
- **Per-mode TURN OFF button.** Every mode can be stopped from the dashboard and returns the system to standby.
- **Relay-safe fan control.** The active-LOW relay input is released to high impedance when the fan is OFF.

---

## 🧩 System Architecture

```mermaid
flowchart LR
    subgraph UI["📱 Phone / Browser"]
        D["Web dashboard<br/>HTML + JS"]
    end

    subgraph MCU["🧠 ESP32 DevKit"]
        direction TB
        S["HTTP server<br/>(port 80)"]
        M{{"Mode manager<br/>enterMode()"}}
        SH["🏠 Smart Home<br/>engine"]
        FI["🔥 Fire<br/>engine"]
        GA["🎮 Game<br/>engine"]
        S --> M
        M --> SH
        M --> FI
        M --> GA
    end

    subgraph HW["🔌 Hardware"]
        direction TB
        L["Blue LED"]
        R["Relay → Fan"]
        DS["Door servo"]
        WS["Window servo"]
        FS["IR flame sensor"]
        A["Red LED + Buzzer"]
        US["HC-SR04"]
        GS["Game servo"]
    end

    D <-- "Wi-Fi · HTTP / JSON" --> S
    SH --> L & R & DS & WS
    FI --> FS & A & DS & WS
    GA --> US & GS
```

The system has four layers: the **browser**, the **HTTP server**, the **mode manager with its three engines**, and the **hardware peripherals**. The door and window servos are shared between Smart Home and Fire mode.

---

## 🛠️ Hardware

<div align="center">

<img src="ignora_prototype.jpg" alt="IGNORA physical hardware prototype" width="760">

<sub>The assembled prototype: a cardboard house model carrying the ESP32, sensors, servos and fan, with the ultrasonic bay and the Rock-Paper-Scissors carousel in front.</sub>

</div>

### Bill of materials

| Qty | Component | Used for |
| :-: | :--- | :--- |
| 1 | ESP32 DevKit (WROOM-32) | Brain, Wi-Fi, web server |
| 3 | SG90 micro servo | Door, window, game carousel |
| 1 | IR flame sensor module (digital output) | Fire detection |
| 1 | HC-SR04 ultrasonic sensor | Hand detection in Game mode |
| 1 | 5 V single-channel relay module | Switching the fan |
| 1 | DC fan | Smart Home fan |
| 1 | Blue LED + resistor | Smart Home light |
| 1 | Red LED + resistor | Fire alarm light |
| 1 | Active buzzer | Fire alarm sound |
| 2 | Resistors (voltage divider) | Lowering the 5 V echo signal to 3.3 V |
| 1–2 | Breadboards, jumper wires | Wiring |
| 1 | 5 V supply (USB or power bank) | Power |
| – | Cardboard and paper | Miniature house and carousel |

---

## 📌 Pinout

| # | Component | ESP32 GPIO | Role and behavior |
| :-: | :--- | :---: | :--- |
| **1** | Phone web dashboard | Wi-Fi, port 80 | Local controller; polls `/status` every 500 ms |
| **2** | ESP32 DevKit | – | Runs the HTTP server, mode manager and `millis()` engines |
| **3** | Blue LED (light) | `13` | Smart Home light |
| **4** | Fan through 5 V relay | `23` | Active-LOW relay; pin is set to high-impedance `INPUT` when OFF |
| **5** | Door servo | `4` | 80° closed, 180° open (shared by Smart Home and Fire) |
| **6** | Window servo | `33` | 80° closed, 180° open (shared by Smart Home and Fire) |
| **7** | IR flame sensor (DO) | `18` | Active-LOW; 1 s warm-up and 100 ms confirmation |
| **8** | Red LED / buzzer | `21` / `22` | Alarm blinks every 200 ms |
| **9** | HC-SR04 TRIG / ECHO | `12` / `14` | Detects a hand within 15 cm; ECHO needs a voltage divider |
| **10** | Game servo | `26` | Base 90°, Rock 30°, Paper 150°, Scissors 165° |

---

## 🔧 Wiring Notes

> These points avoid the most common problems with this build.

- **Level-shift the HC-SR04 ECHO pin.** The sensor outputs 5 V and the ESP32 GPIOs accept 3.3 V, so use a resistor divider on `ECHO` (GPIO 14).
- **Power servos from a stable 5 V source** and **share the ground** with the ESP32. Servo current peaks can reset the board if they are powered from the 3.3 V pin.
- **The relay module is active-LOW.** The firmware drives the pin LOW to switch the fan on and releases it (`INPUT`) when off, so the relay stays off during boot.
- **The flame sensor is active-LOW.** Adjust its potentiometer until the on-board LED reacts to a lighter or candle at a safe distance, not to room light.
- **Keep the usable gesture range 30° to 165°.** The scissors angle is 165° because the servo was not reliable near 180° in this build.

---

## 🧠 How Each Mode Works

### 🏠 Smart Home
1. Tap a device on the dashboard (**Light**, **Fan**, **Door** or **Window**).
2. The ESP32 toggles the pin or servo and reports the new state in `/status`.
3. Leaving the mode saves all four states, and returning to it restores them.

### 🔥 Fire Safety

```mermaid
stateDiagram-v2
    [*] --> Standby: Arm Fire mode
    Standby --> WarmUp: 1 s warm-up
    WarmUp --> Monitoring
    Monitoring --> Confirming: flame pin goes LOW
    Confirming --> Monitoring: flame gone before 100 ms
    Confirming --> Alarm: flame persists 100 ms
    Alarm --> Monitoring: flame gone
    Monitoring --> [*]: TURN OFF
    note right of Alarm
        Door and window open to 180°
        Red LED and buzzer blink every 200 ms
        Dashboard shows the fire alert
    end note
```

When the flame disappears, the alarm stops, the door and window close to 80°, and the system returns to silent monitoring.

### 🎮 Game (Rock-Paper-Scissors)

```mermaid
flowchart LR
    A["Ready<br/>servo at 90°"] -->|"hand ≤ 15 cm<br/>and 3 s since last throw"| B["random 1..3"]
    B --> C["Rock 30° / Paper 150° / Scissors 165°"]
    C -->|"hold 1.9 s"| D["Return to 90°"]
    D -->|"wait 1.6 s"| A
```

Distance is calculated from the echo time `t` (in µs) as `d = t × 0.0343 / 2` cm. The servo pulse is mapped from 500 µs (0°) to 2500 µs (180°).

---

## 🌐 Web Dashboard and HTTP API

The dashboard is a single page embedded in the sketch. You can also control IGNORA directly with any HTTP client.

| Route | Parameters | Description |
| :--- | :--- | :--- |
| `GET /` | – | Serves the dashboard |
| `GET /status` | – | Returns the current state as JSON |
| `GET /setMode` | `val=0..3` | `0` Smart Home, `1` Fire, `2` Game, `3` Idle / OFF |
| `GET /toggle` | `device=light\|fan\|door\|window` | Toggles one device (switches to Smart Home mode first) |
| `GET /toggleFireMode` | – | Arms Fire mode, or turns it off if already armed |

Example response from `/status`:

```json
{
  "mode": 1,
  "light": 0,
  "fan": 0,
  "door": 1,
  "window": 1,
  "fireDetected": 1,
  "gesture": "GAME MODE OFF"
}
```

---

## 🚀 Getting Started

### Prerequisites

- [Arduino IDE](https://www.arduino.cc/en/software) 2.x
- **ESP32 board package** by Espressif (Boards Manager)
- **ESP32Servo** library (Library Manager)
- A 2.4 GHz Wi-Fi network or phone hotspot (the ESP32 does not support 5 GHz)

### Steps

1. **Clone the repository**
   ```bash
   git clone https://github.com/<your-username>/IGNORA-A-Multi-Mode-IoT-System-.git
   cd IGNORA-A-Multi-Mode-IoT-System-
   ```
2. **Open** `ignora_firmware.ino` in the Arduino IDE.
3. **Set your Wi-Fi credentials** at the top of the sketch:
   ```cpp
   const char* ssid     = "YOUR_WIFI_NAME";
   const char* password = "YOUR_WIFI_PASSWORD";
   ```
4. **Select the board** (*ESP32 Dev Module*) and the correct COM port, then **upload**.
5. **Open the Serial Monitor** at `115200` baud and read the printed IP address.
6. **Open that address** (for example `http://192.168.x.x`) in your phone browser. Your phone must be on the same network.

> 🔐 **Never commit real Wi-Fi credentials.** Keep placeholders in the repository, or move them to a separate `secrets.h` file and add it to `.gitignore`.

### Troubleshooting

| Problem | Likely cause and fix |
| :--- | :--- |
| Serial Monitor shows garbage | Set the baud rate to `115200` |
| ESP32 restarts after ~30 s | The Wi-Fi network was not found; check the name and password, and use 2.4 GHz |
| Dashboard does not load | Phone is on a different network, or the IP address is wrong |
| Board resets when servos move | Servos share the 3.3 V pin; power them from a stable 5 V source with common ground |
| Fire alarm triggers by itself | Turn the sensor potentiometer; avoid strong sunlight or lamps near the sensor |
| Game never triggers | Check the HC-SR04 wiring and the ECHO voltage divider; hold your hand within 15 cm |
| Scissors position is wrong | Re-calibrate `GAME_SCISSORS` (keep it at or below 165°) |

---

## 📁 Project Structure

```text
IGNORA-A-Multi-Mode-IoT-System-/
├── ignora_firmware.ino     # Complete ESP32 sketch (server, dashboard, 3 mode engines)
├── ignora_overview.png     # 3D overview and GPIO map
├── ignora_prototype.jpg    # Photo of the physical prototype
└── README.md
```

---

## 🎛️ Tuning Parameters

All of these are constants near the top of the sketch.

| Constant | Default | Meaning |
| :--- | :---: | :--- |
| `FIRE_ARM_DELAY_MS` | `1000` | Warm-up after arming Fire mode |
| `FIRE_CONFIRM_MS` | `100` | How long a flame must persist before the alarm |
| `DOOR_CLOSED` / `DOOR_OPEN` | `80` / `180` | Door servo angles (degrees) |
| `WINDOW_CLOSED` / `WINDOW_OPEN` | `80` / `180` | Window servo angles (degrees) |
| `GAME_BASE` | `90` | Neutral standby angle |
| `GAME_ROCK` / `GAME_PAPER` / `GAME_SCISSORS` | `30` / `150` / `165` | Gesture angles |
| `HAND_DEBOUNCE_MS` | `3000` | Minimum time between two throws |
| `GESTURE_HOLD_TIME` | `1900` | How long a gesture is held |
| `BASE_RETURN_TIME` | `1600` | Wait at base before the next throw |
| `WIFI_TIMEOUT_MS` | `30000` | Restart if Wi-Fi is not found |

---

## ⚠️ Limitations and Safety Notice

IGNORA is an **educational prototype**, not a certified product.

- **Not a certified fire alarm.** Never rely on it to protect people or property. A real installation must use approved smoke and fire detectors.
- **No authentication and no encryption.** The dashboard uses plain HTTP, so anyone on the same network can control the device. Use it on a trusted network only.
- **Single flame sensor.** The IR sensor sees only a narrow cone and can be affected by sunlight or lamps.
- **Miniature scale.** Servos move a cardboard door and window model, not real fittings.
- **Do not switch mains voltage** through the relay without proper isolation and supervision.

---

## 🔭 Future Work

- Add password protection and HTTPS to the dashboard
- Add a smoke or gas sensor (for example MQ-2) for a second fire indicator
- Send an alert to the phone (push or SMS) when a fire is confirmed
- Add a score counter and a win/lose result to the game
- Switch to an asynchronous web server and WebSockets for instant updates
- Replace the cardboard model with a 3D-printed enclosure

---

## 👥 Team

| Name | Student ID |
| :--- | :---: |
| **Pial Ahmed Shosi** | 23201162 |
| **Sathi Rani Das** | 22101110 |
| **Tithi Halder** | 23201149 |

Department of Computer Science and Engineering, **University of Asia Pacific**
Course: **CSE 316, Microprocessors and Microcontrollers Lab**

---

<div align="center">

*If this project helped you, consider giving it a ⭐*

</div>
