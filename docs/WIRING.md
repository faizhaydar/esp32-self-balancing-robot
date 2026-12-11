# Wiring

All pin numbers are ESP32 GPIO numbers and are defined in [`config.h`](../firmware/esp32_balancing_robot/config.h). If you wire yours differently, change them there.

## Power

```mermaid
flowchart LR
    BAT["2x 18650<br/>(2S, ~7.4 V)"] --> XL["XL4015<br/>set to 5 V"]
    BAT --> LM["LM2596<br/>set to 5 V"]
    XL -->|"VM (motor power)"| TB["TB6612FNG"]
    LM -->|VIN| ESP["ESP32"]
    ESP -->|3V3| MPU["MPU6050"]
    GND["All GND connected together"]
```

- The motors and the ESP32 have **separate** buck converters, so motor current spikes do not reset the ESP32.
- All grounds (battery, both converters, ESP32, TB6612FNG, MPU6050) must be connected together.
- Set both converters to 5 V with a multimeter **before** connecting anything.

> [!WARNING]
> **USB and the LM2596 must never power the ESP32 at the same time.** Before plugging in USB to upload, disconnect the LM2596 output from VIN. Reconnect it after unplugging USB.

## Signal connections

### MPU6050 (tilt sensor)

| MPU6050 | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

Mount it firmly; any wobble in the sensor shows up as wobble in the robot. If you re-mount it, the balance angle changes. Let auto-trim learn it again and press **Save angle**.

### TB6612FNG (motor driver)

| TB6612FNG | ESP32 / other | Meaning |
|---|---|---|
| PWMA | GPIO 25 | left motor speed |
| AIN1 | GPIO 26 | left motor direction |
| AIN2 | GPIO 27 | left motor direction |
| PWMB | GPIO 32 | right motor speed |
| BIN1 | GPIO 33 | right motor direction |
| BIN2 | GPIO 14 | right motor direction |
| STBY | GPIO 13 | driver on (HIGH) |
| VM | XL4015 5 V output | motor power |
| VCC | 3V3 | logic power |
| GND | GND | |
| AO1 / AO2 | left motor | |
| BO1 / BO2 | right motor | |

### Wheel encoders (N20 hall encoders)

| Encoder | ESP32 |
|---|---|
| Left channel A (C1) | GPIO 18 |
| Left channel B (C2) | GPIO 19 |
| Right channel A (C1) | GPIO 16 |
| Right channel B (C2) | GPIO 17 |

Channel A triggers an interrupt; channel B tells the direction.

## First-power-on checks

1. **Encoder direction.** In the Serial Monitor, send `c` to turn on the status line, then roll the robot forward across the table by hand. `Pos` must go **up**. If it stays near zero, one encoder counts backwards; if it goes down, both do. Flip `LEFT_ENCODER_DIR` / `RIGHT_ENCODER_DIR` in `config.h` until it is right.
2. **Ticks per wheel turn.** Send `z`, turn one wheel exactly 10 times, and divide the tick count by 10. Our robot gives 358. Put your number in `TICKS_PER_WHEEL_TURN`.
3. **Motor direction.** When the robot leans forward, both wheels must roll forward to catch it. If one wheel turns the wrong way, flip its `_MOTOR_DIR`.
