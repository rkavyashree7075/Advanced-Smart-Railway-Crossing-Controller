# Smart Railway Crossing Controller (ESP32)

An automated railway crossing built with an ESP32 and simulated in Wokwi. It tracks trains in both directions, warns road users, closes two gates and reopens them once the crossing is clear.

Course case study for 23CSE102 Computer Hardware Essentials, B.Tech CSE.

![Circuit in Wokwi](images/circuit.png)

## Features

- Separate train counts for each direction
- 5-second warning before the gates start closing
- Two servo gates with gradual movement
- 3-second clearance wait before reopening
- Ultrasonic obstacle check that holds the gates closed or stops them opening
- Emergency stop, unmatched-exit fault and reset
- Status on a 16x2 I2C LCD

## Components

| Component | Qty |
|---|---|
| ESP32 DOIT DevKit V1 | 1 |
| SG90 servo motor | 2 |
| Push button | 6 |
| HC-SR04 ultrasonic sensor | 1 |
| Red, green and heartbeat LEDs | 3 |
| Buzzer | 1 |
| 16x2 I2C LCD (0x27) | 1 |
| Resistors and jumper wires | as required |

## Pin connections

| Part | GPIO |
|---|---|
| West / East servo | 18 / 19 |
| Warning / Road / Heartbeat LED | 25 / 26 / 23 |
| Buzzer | 27 |
| Ultrasonic TRIG / ECHO | 5 / 34 |
| East entry / West exit | 13 / 14 |
| West entry / East exit | 16 / 17 |
| Emergency / Reset | 32 / 33 |
| LCD SDA / SCL | 21 / 22 |

On real hardware, the HC-SR04 ECHO pin outputs 5 V, so use a voltage divider before GPIO 34.

## How it works

`ROAD_OPEN → WARNING → GATE_CLOSING → TRAIN_PASSING → CLEARANCE_CHECK → GATE_OPENING → ROAD_OPEN`

Emergency stop or an unmatched exit moves the system to `SYSTEM_FAULT`.

## Run it

1. Create a new ESP32 project on [Wokwi](https://wokwi.com).
2. Copy in `sketch.ino` and `libraries.txt`.
3. Wire the parts as in the pin table and start the simulation.

See [test cases](docs/test-cases.md).

## Known limitations

- Train detection is simulated with push buttons.
- An obstacle does not stop gates that are already closing.
- A fault raised while trains are counted cannot be reset without restarting, because exit buttons are ignored during a fault.

## Future work

Train sensors, IoT alerts over Wi-Fi, camera-based obstacle detection, GPS tracking, battery backup and a monitoring dashboard.
