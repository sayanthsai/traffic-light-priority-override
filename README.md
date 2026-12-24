# Traffic Light Priority Override

Four-way traffic light that lets an emergency vehicle turn its own direction green from a phone.

**Board:** ESP32 Dev Module

## Photos

![Traffic Light Priority Override photo](images/photo.png)

## Circuit diagram

![Traffic Light Priority Override circuit diagram](images/circuit.png)

## How it works

- Normally the four sides cycle through green, yellow and red.
- When a direction is chosen on the web page, the other sides go yellow and then red, and that side goes green.
- If the phone disconnects for 10 seconds, the normal cycle returns.

## Wiring

| Part | Part pin | GPIO |
|---|---|---|
| WS2812 strip, 12 LEDs (3 per side) | DIN | 23 |

Also connect power and ground for every part.

## Libraries

Use the esp32 board package by Espressif, version 3.x.

Install these from the Arduino Library Manager:

- ESP Async WebServer (ESP32Async)
- Async TCP (ESP32Async)
- FastLED

## Setup

1. Open [`traffic-light-priority-override.ino`](traffic-light-priority-override.ino) in the Arduino IDE and choose the board.
2. Upload the sketch and open the Serial Monitor to check that it starts.

## Notes

- The WiFi network is open by default. Set a password for real use.
