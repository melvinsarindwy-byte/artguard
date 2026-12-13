# ArtGuard – Intelligent Artwork Protection Monitor

Projeto I – 2026/2027 – DEEC, Universidade de Coimbra

Student: Yuanyi Jiang – 2024189848 – PL5 (individual project)

ArtGuard protects an artwork in an exhibition room. It detects visitors who get
too close and strong light / camera flash, and warns them in real time.

**Demo video:** https://youtu.be/1i5okTlGkdQ

## How it works

| Part | Role |
|---|---|
| HC-SR04 ultrasonic sensor | Visitor distance |
| LDR (light sensor) | Strong light and camera flash |
| ESP32-C6-DevKitC-1 | Decides the state: SAFE, WARNING or ALERT |
| LEDs (green / yellow / red), buzzer, 16x2 LCD | Warn the visitor |
| Wi-Fi access point + web page | Live dashboard on any phone or PC |

| State | When | LCD message |
|---|---|---|
| SAFE | Nobody close, normal light | `Enjoy the art :)` |
| WARNING | Closer than 30 cm / light > 2000 | `Please step back` / `Light too strong` |
| ALERT | Closer than 15 cm / light > 2700 | `TOO CLOSE! BACK!` / `NO FLASH PHOTOS!` |

## Using it

1. Power the board (USB or power bank).
2. Connect a phone or PC to the Wi-Fi network **ArtGuard** (password `artguard123`).
3. Open **http://192.168.4.1** in a browser.

## Repository

| Path | Content |
|---|---|
| `esp32c6/artguard_wifi/` | **Final code** (sensors, alerts, LCD, Wi-Fi dashboard) |
| `esp32c6/teste_sensores_c6/`, `esp32c6/medicao_rapida_c6/` | A1 – sensor tests |
| `esp32c6/teste_leds/` | A2 – LED wiring test |
| `docs/` | Test log, wiring diagram, photos |

## Wiring (ESP32-C6)

| Component | Pins |
|---|---|
| HC-SR04 | VCC 3V3, Trig GPIO18, Echo GPIO19, GND |
| LDR | 3V3 – LDR – GPIO2 – 10 kΩ – GND |
| LEDs | green GPIO0, yellow GPIO1, red GPIO3 (each with a resistor) |
| Buzzer | signal GPIO21 |
| LCD 16x2 | RS 22, E 23, D4–D7 → GPIO 4–7, RW GND |

Arduino IDE: board **ESP32C6 Dev Module** (esp32 by Espressif ≥ 3.0), Serial 115200.

## Next steps

- Male–female wires to mount the sensors inside the pedestal
- I2C LCD (4 wires instead of 12)
