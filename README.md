# ESP32 Self-Balancing Robot

A two-wheeled robot that balances itself like a person on a Segway, and can be driven from any phone over Wi-Fi. No app needed: the robot creates its own Wi-Fi network and serves the control page itself.

![Platform](https://img.shields.io/badge/platform-ESP32-blue) ![Arduino](https://img.shields.io/badge/Arduino-IDE%202.x-00979D) ![License](https://img.shields.io/badge/license-MIT-green)

<p align="center">
  <img src="docs/images/robot.jpg" height="420" alt="The robot: a three-level 3D-printed body with two 18650 batteries on top and two small wheels">
  &nbsp;
  <img src="docs/images/demo.webp" height="420" alt="The robot balancing on a wooden floor and recovering after being pushed by hand">
  <br><em>Left: the robot. Right: balancing on its own and recovering from pushes (<a href="docs/media/demo.mp4">full 22-second video</a>).</em>
</p>

## Features

- **Balances on two wheels.** 200 times per second it measures its lean with an MPU6050 and drives the wheels to stay upright.
- **Phone remote control.** Drive with an on-screen joystick (or the arrow keys on a laptop). Works on iPhone, Android and laptops.
- **Auto-trim.** While parked, the robot finds its own balance angle and remembers it, so swapping the battery or adding a small load does not require re-tuning by hand.
- **Live tuning.** Change every controller gain from the browser and run a built-in 15-second "stillness test" to compare settings with numbers instead of guesses.
- **Safety first.** Motors cut out when the robot falls over, the robot stops if the phone disconnects, and start-up calibration refuses to run while the robot is moving.

<p align="center">
  <img src="docs/images/phone-control-page.png" width="640" alt="Phone control page: live tilt and motor power, joystick, speed sliders, tuning panel and console">
  <br><em>The control page the robot serves at 192.168.4.1</em>
</p>

## Hardware

| Part | Qty | Role |
|---|---|---|
| ESP32 WROOM-32 dev board | 1 | Brain: control loop, Wi-Fi, web page |
| MPU6050 (GY-521) | 1 | Gyroscope + accelerometer, measures the lean |
| TB6612FNG motor driver | 1 | Drives both motors |
| N20 gear motor with hall encoder | 2 | Wheels (43 mm), encoders measure wheel movement |
| 18650 Li-ion cell | 2 | Power (2S, about 7.4 V) |
| XL4015 buck converter | 1 | Battery to 5 V for the motors |
| LM2596 buck converter | 1 | Battery to 5 V for the ESP32 |
| 3D-printed body | 1 | Three levels held by four pillars, designed and built by the team |

<p align="center">
  <img src="docs/images/robot-inside.jpg" width="380" alt="View into the robot from the front: battery holder at the top, a tangle of jumper wires connecting the ESP32, motor driver and buck converters in the middle, and the MPU6050 on the bottom level between the wheels">
  <br><em>Inside: batteries on top, the ESP32, motor driver and buck converters in the middle, and the MPU6050 on the bottom level near the wheels.</em>
</p>

Full pin table and power diagram: [docs/WIRING.md](docs/WIRING.md).

> [!WARNING]
> Never plug in USB while the LM2596 output is connected to the ESP32's VIN pin. Disconnect it first, then upload.

## How it works

Balancing is like keeping a broom upright on your hand: when it starts to fall forward, you move your hand forward under it. The robot does the same with its wheels.

```mermaid
flowchart LR
    IMU["MPU6050<br/>gyro + accelerometer"] --> F["Complementary filter<br/>lean angle"]
    ENC["Wheel encoders"] --> W["Wheel speed<br/>and position"]
    PHONE["Phone joystick<br/>(Wi-Fi)"] --> T["Target speed<br/>and position"]
    F --> C{{"Controller<br/>Kp, Kd, Kv, Ke"}}
    W --> C
    T --> C
    C --> M["TB6612FNG"] --> MOT["Motors"]
```

Every 5 ms the controller adds up four "reasons to move":

| Gain | Looks at | In plain words |
|---|---|---|
| **Kp** | lean angle | leaning more, so drive harder under the lean |
| **Kd** | how fast it is tipping | tipping quickly, so react before the lean gets big |
| **Kv** | wheel speed | wheels are rolling, so calm them down |
| **Ke** | distance from target | drifted away, so come back |

A step-by-step explanation for non-engineers is in [docs/HOW_IT_WORKS.md](docs/HOW_IT_WORKS.md).

## Results

We tuned the robot with the built-in measurement (15 s per setting, 200 samples per second). Lower sway is better.

| Setting | Lean sway | Position sway | Avg. motor power |
|---|---|---|---|
| Start of the tuning sweep (Kp 40, Kd 2) | 0.75 deg | 0.94 cm | 62 |
| More Kp (Kp 48, Kd 2) | 0.64 deg | 0.66 cm | 69 |
| **Final (Kp 48, Kd 1.2, Kv 30, Ke 1000)** | **0.41 deg** | **0.41 cm** | **30** |

Lean sway fell by about 45%, the motors work half as hard, and the motors reverse direction about half as often (22 instead of 40 times per second), so the robot buzzes much less. Full data and what we learned: [docs/TUNING.md](docs/TUNING.md).

## Getting started

1. Install **Arduino IDE 2.x** and the **esp32 by Espressif** board package. Select the board **ESP32 Dev Module**.
2. Open `firmware/esp32_balancing_robot/esp32_balancing_robot.ino`. The `config.h` and `web_page.h` tabs open with it.
3. Check `config.h`. If your wiring differs, change the pins there. If a motor or encoder runs the wrong way, flip its `_DIR` value.
4. Disconnect the LM2596 output from VIN, plug in USB and click **Upload**. If it says *"No serial data received"*, hold the **BOOT** button while it connects.
5. Unplug USB, reconnect the LM2596, then switch the robot on **lying still** for 5 seconds (gyro calibration).
6. Join the Wi-Fi **RobotBalancing** (password `robot1234`) and open **http://192.168.4.1**.
7. Stand the robot up. Let it stand for about a minute so auto-trim can learn its balance angle, then press **Save angle**.
8. Start driving at a low top speed (0.08 m/s) and raise it slowly.

### Commands

Type these in the page's **Console** or the Arduino Serial Monitor (115200 baud). Letter, then a number.

| Command | Meaning | Example |
|---|---|---|
| `p` `i` `d` `v` `e` | set Kp, Ki, Kd, Kv, Ke | `p48`, `d1.2` |
| `t` | set the balance angle | `t-2` |
| `m` | minimum motor power (dead-zone) | `m10` |
| `s` | top driving speed in m/s | `s0.12` |
| `b` | turn strength | `b40` |
| `a` | auto-trim on/off (`a1` / `a0`) | `a` |
| `w` | save the balance angle to memory | `w` |
| `u` | measure stillness for N seconds | `u15` |
| `g` / `q` | start / stop the motors | `q` |
| `n` | encoder ticks per wheel turn | `n358` |
| `z` | reset the position to zero | `z` |
| `?` / `h` | show settings / help | `?` |

## Project structure

```
esp32-self-balancing-robot/
├── firmware/esp32_balancing_robot/
│   ├── esp32_balancing_robot.ino   main program: sensors, controller, Wi-Fi
│   ├── config.h                    all settings: pins, directions, gains
│   └── web_page.h                  the phone control page
└── docs/
    ├── HOW_IT_WORKS.md             plain-language explanation
    ├── WIRING.md                   pins and power
    ├── TUNING.md                   how we tuned it, with data
    ├── JOURNAL.md                  build log: problems and fixes
    ├── images/                     photos, demo animation, screenshot
    └── media/                      full demo video
```

## Team

| Name | Contribution |
|---|---|
| **Faiz Haydar Akmal** ([@faizhaydar](https://github.com/faizhaydar)) | Firmware, control system, tuning, Wi-Fi control |
| **Anthony Halim** | Electrical: wiring and power system |
| **Nico Wirawan** | Mechanical: design and build of the robot body |

## Roadmap

- [ ] Gain profiles ("normal" and "carrying a load") switchable from the phone
- [ ] Slope compensation so it can climb gentle ramps
- [ ] LQR controller computed from a model of the robot, compared with the hand-tuned gains
- [ ] Obstacle avoidance with a distance sensor
- [ ] OLED "face" for expressions

## Acknowledgements

Debugging, tuning analysis and documentation were done with help from Claude (Anthropic's AI assistant).

## License

[MIT](LICENSE)
