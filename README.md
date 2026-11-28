# 🌊 Smart FloodGuard – IoT Flood Early Warning System

**ESP32-based water-level monitoring, rapid-rise detection, and emergency alerting.**

[![Run on Wokwi](https://img.shields.io/badge/Simulate%20on-Wokwi-blue?logo=arduino&logoColor=white)](https://wokwi.com/projects/481951646102776833)

## 🖥️ Live Simulation

**▶ [Click here to run the simulation on Wokwi](https://wokwi.com/projects/481951646102776833)**

### 📸 Simulation Screenshots

#### 1. SAFE State (Normal Water Level)
🟢 *Green LED is active, water level at normal range (23.8%), OLED display monitors status.*
![SAFE State](simulation_safe.png)

#### 2. DANGER State (High Flood Level)
🔴 *Red LED is active, buzzer alarmed, water level at dangerous range (88.6%).*
![DANGER State](simulation_danger.png)

#### 3. RAPID RISE Warning State
⚠️ *Red LED active, rapid-rise alert triggered due to sudden surge in water level (100.0%).*
![Rapid Rise Warning State](simulation_rapid_rise.png)

## 📋 Overview

Smart FloodGuard is an IoT prototype that:
- Measures water level using an ultrasonic sensor
- Classifies readings into **SAFE** (green), **WARNING** (yellow), and **DANGER** (red) states
- Detects rapid rises in water level
- Displays status on an OLED screen
- Sounds a buzzer alarm during DANGER conditions
- Reads temperature and humidity via DHT22

## 🔧 Hardware Components (Wokwi Simulation)

| Component | GPIO | Purpose |
|---|---|---|
| HC-SR04 Ultrasonic (TRIG) | GPIO 5 | Water distance measurement |
| HC-SR04 Ultrasonic (ECHO) | GPIO 18 | Echo return signal |
| Green LED | GPIO 25 | SAFE indicator |
| Yellow LED | GPIO 26 | WARNING indicator |
| Red LED | GPIO 27 | DANGER indicator |
| Active Buzzer | GPIO 14 | Audible alarm |
| DHT22 (data) | GPIO 15 | Temperature & humidity |
| SSD1306 OLED (SDA) | GPIO 21 | Status display |
| SSD1306 OLED (SCL) | GPIO 22 | Status display |

## 🚀 Run on Wokwi

### Option 1: Wokwi Web Editor
1. Go to [wokwi.com](https://wokwi.com)
2. Create a **New Project → ESP32**
3. Replace the default sketch code with the contents of `sketch.ino`
4. Switch to the **diagram.json** tab and replace with the contents of `diagram.json`
5. Add a `wokwi.toml` file with the contents provided
6. Click **▶ Start Simulation**

### Option 2: Wokwi for VS Code
1. Install the [Wokwi for VS Code extension](https://marketplace.visualstudio.com/items?itemName=Wokwi.wokwi-vscode)
2. Open this folder in VS Code
3. Build with PlatformIO (uses `platformio.ini`)
4. Press `F1` → **Wokwi: Start Simulator**

## 🎮 Testing in Wokwi

In the Wokwi simulator, you can **click on the HC-SR04 ultrasonic sensor** and use the slider to change the simulated distance. This simulates rising/falling water levels:

| Slider Distance | Simulated Water Level | Expected State |
|---|---|---|
| 30 cm | 0 cm (0%) | 🟢 SAFE |
| 20 cm | 10 cm (40%) | 🟡 WARNING |
| 12 cm | 18 cm (72%) | 🔴 DANGER + Buzzer |
| 5 cm | 25 cm (100%) | 🔴 DANGER + Buzzer |

**Rapid-rise test:** Move the slider quickly from 25 cm to 10 cm within 10 seconds to trigger the rapid-rise warning.

You can also click the **DHT22 sensor** to adjust temperature and humidity values.

## ⚡ Alert Logic

| State | Water Level | Actions |
|---|---|---|
| **SAFE** | Below 40% | Green LED on; routine monitoring |
| **WARNING** | 40%–69% | Yellow LED on; warning notification |
| **DANGER** | ≥70% | Red LED + buzzer; urgent notification |

**Rapid Rise:** If water rises ≥3 cm within 10 seconds, a rapid-rise warning activates regardless of absolute level.

## 📊 Serial Monitor Output

```
════════════════════════════════
Distance:    15.0 cm
Water Level: 15.0 cm
Percentage:  60.0 %
State:       WARN
Temp:        28.0 °C  Humidity: 65 %
```

## 🏗️ Configuration

Edit these constants in `sketch.ino` to match your physical setup:

```cpp
const float SENSOR_HEIGHT_CM = 30.0;   // Distance: sensor → tank bottom
const float MAX_WATER_DEPTH  = 25.0;   // Usable water depth = 100%
const float THRESHOLD_WARNING = 40.0;  // WARNING threshold (%)
const float THRESHOLD_DANGER  = 70.0;  // DANGER threshold (%)
const float RAPID_RISE_LIMIT_CM = 3.0; // Rapid rise trigger (cm)
```

## ⚠️ Disclaimer

This is an **educational prototype**, not a certified flood warning system. Do not use for real evacuation decisions without proper engineering validation and coordination with authorities.
