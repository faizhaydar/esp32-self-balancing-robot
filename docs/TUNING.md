# Tuning

Tuning means finding the gains (Kp, Kd, Kv, Ke, ...) that make the robot stand still without shaking or drifting. This page shows how we did it and the numbers we measured.

## Measure, don't guess

Watching the robot and saying "looks a bit better" does not work: two runs of the same setting can look different. So the firmware has a built-in test. Press **Measure** on the phone page (or send `u15`) and the robot records itself 200 times per second for 15 seconds, then reports:

```
MEASURE tilt -1.26 sway 0.408 deg | pos 3.5 sway 0.41 range 2.0 cm | power 30 flips/s 21.9
```

| Value | Meaning | Better when |
|---|---|---|
| `sway` (deg) | how much the lean angle wobbles (standard deviation) | lower |
| `sway` / `range` (cm) | how much it rocks back and forth | lower |
| `power` | average motor power (0..255) | lower: less effort, less heat, longer battery |
| `flips/s` | how often the motors reverse direction | lower: less buzzing |

We ranked settings with **score = lean sway + 0.15 x position sway (cm)**.

## Our tuning order

1. **Directions first.** Encoders must count up when the motor gets positive power, and the wheels must roll *under* the lean. Most "it runs away in one direction" problems were sign errors, not bad gains.
2. **Ticks per wheel turn.** Turn a wheel 10 times by hand and count. Ours is 358.
3. **Balance angle (`t`).** Hold the robot at its balance point and read the angle. Auto-trim now refines it automatically.
4. **Kp, then Kd.** Raise Kp until it stands; add Kd until the slow wobble is gone but before it starts to buzz.
5. **Kv and Ke.** These stop it rolling away and bring it back to its spot.
6. **Fine-tune all of them**, one at a time, measuring each change.

## Results

All runs: Ki 0, balance angle -2 deg, 15-second measurement. Each row changes one or two values from the best setting found so far.

| Setting | Lean sway (deg) | Position sway (cm) | Power | Flips/s | Score |
|---|---|---|---|---|---|
| Start: Kp 40, Kd 2, Kv 30, Ke 1000, m 10 | 0.753 | 0.94 | 62 | 39.8 | 0.894 |
| Balance angle -2.5 | 0.738 | 1.30 | 63 | 39.1 | 0.933 |
| Ke 1500 | 0.816 | 0.92 | 55 | 32.8 | 0.954 |
| Ke 700 | 0.811 | 0.82 | 63 | 35.5 | 0.934 |
| Kv 25 | 0.817 | 1.38 | 64 | 37.9 | 1.024 |
| Kv 33 | 1.197 | 0.95 | 66 | 36.5 | 1.340 |
| Kp 48 | 0.635 | 0.66 | 69 | 40.7 | 0.734 |
| Kp 56 | 0.668 | 1.00 | 76 | 41.1 | 0.818 |
| Kp 48, Kd 2.5 | 0.710 | 0.70 | 90 | 41.1 | 0.815 |
| Kp 48, Kd 1.5 | 0.574 | 0.94 | 46 | 32.9 | 0.715 |
| Kp 48, Kd 1.0 | 0.513 | 0.52 | 28 | 19.4 | 0.591 |
| **Kp 48, Kd 1.2 (final)** | **0.408** | **0.41** | **30** | **21.9** | **0.470** |
| Kp 48, Kd 1.2, Ke 1300 | 0.440 | 0.43 | 29 | 20.1 | 0.505 |
| Kp 55, Kd 1.2 | 0.529 | 1.01 | 43 | 30.4 | 0.681 |
| Kp 48, Kd 1.2, min power 15 | 0.803 | 1.30 | 48 | 34.5 | 0.998 |
| Kp 48, Kd 0.5 | fell after 5.8 s | | | | |

## What we learned

- **Kd was too high.** Lowering it from 2 to 1.2 helped more than anything else. Kd reacts to how fast the robot tips, which also means it reacts to sensor noise; too much of it makes the motors twitch constantly. Too little (0.5) and the robot falls.
- **Kv has a hard limit.** Kv 30 works, 33 is clearly worse, 35 made the robot rock harder and harder until it fell. We stay safely below the limit.
- **The balance angle moves when the weight moves.** Swapping the battery pack shifted the balance angle from about -7 to about -1.5 deg. This is why we added auto-trim.
- **Perfect stillness is not possible** with these parts. The small N20 gearboxes have a little play (backlash), and the wheel speed is only measured every 50 ms. A residual sway of about 0.4 deg and 0.4 cm is close to what this hardware can do.

## Carrying a load

Putting an object on top raises the centre of mass and makes the motors respond more slowly. With the final gains the robot started swinging back and forth while driving with a load. In a simple simulation, the robot with a raised centre of mass survived only 2 of 32 test runs with the final gains. With **Kp 48, Kd 2, Kv 22, Ke 1000** it survived all 64 runs (32 with the load, 32 without). These are simulation results, not yet confirmed on the real robot. If you plan to carry things, start from those values.

We also tried, in simulation, a guard that lowers Kv automatically when it detects the swinging. It did not work: with a heavy load the swings grow from small to falling in 2 to 5 seconds, faster than the guard can reliably detect them. Adapting the gains properly needs a model of the robot (see the LQR item in the roadmap).
