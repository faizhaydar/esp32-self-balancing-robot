# How it works (no engineering background needed)

## The big idea

Try balancing a broom upright on your palm. When it starts to fall forward, you move your hand forward, under it. If you move too little, it falls; too much, and you overshoot and have to chase it back.

Our robot is that broom, and its wheels are your hand. 200 times every second it asks: *"Which way am I leaning, and how fast am I tipping?"* and rolls its wheels underneath itself to catch the fall.

## 1. Knowing how much it leans

The **MPU6050** chip has two sensors that are each good at one thing:

| Sensor | Good at | Bad at |
|---|---|---|
| Gyroscope | measuring how fast the robot rotates, instantly and smoothly | slowly drifting: add up its readings for a minute and the angle is wrong |
| Accelerometer | knowing where "down" is (it feels gravity) | being shaken by every bump and motor jerk |

So we mix them: **99% gyroscope + 1% accelerometer**, recalculated every 5 ms. The gyroscope gives a smooth, fast answer, and the small accelerometer share quietly pulls it back towards the truth so it never drifts away. This is called a **complementary filter**.

At start-up the robot measures what the gyroscope reads while standing perfectly still, and subtracts that from every later reading. If you move the robot while it calibrates, it notices and starts again; otherwise it would believe it is always tipping.

## 2. Knowing where the wheels are

Each motor has a small magnet and a sensor (an **encoder**) that sends a pulse as the wheel turns: 358 pulses for one full wheel turn. Counting pulses tells us **how far** the robot has rolled; counting them over 50 ms tells us **how fast**.

## 3. Deciding what to do: the four ingredients

Every 5 ms the robot adds up four "reasons to move" and sends the total to the motors:

```
motor power = Kp x (lean)
            + Kd x (how fast it is tipping)
            + Kv x (how fast the wheels are rolling)
            + Ke x (how far it has drifted from where it should be)
```

| Ingredient | Everyday meaning | Too small | Too big |
|---|---|---|---|
| **Kp** (lean) | "I'm leaning, move under it" | falls over slowly | shakes back and forth quickly |
| **Kd** (tipping speed) | "I'm tipping fast, react early" | wobbly, overshoots | buzzes and jitters (amplifies sensor noise) |
| **Kv** (wheel speed) | "Don't race off" | rolls away faster and faster | slow, growing back-and-forth swings |
| **Ke** (position) | "Go back to your spot" | drifts across the room | rocks back and forth around its spot |

The **K** numbers are the "gains": how strongly each reason counts. Finding good values is called **tuning** (see [TUNING.md](TUNING.md)).

There is a surprising twist: to roll back to its spot, the robot first has to lean towards it, and to lean that way it must briefly drive the *opposite* way. That is why the Kv and Ke terms look like they have the "wrong" sign in the code. It is the same thing you do with the broom: to walk it to the left, you first nudge your hand slightly to the right.

### The balance angle

The sensor is never mounted perfectly straight, and the weight is never perfectly centred. So "balanced" is not exactly 0 degrees. The robot needs to know the reading at which it is truly balanced: the **balance angle** (`t` in the commands). If it is off by even one degree, the robot constantly tries to lean the wrong way and drifts to one side.

### Small motor dead-zone

Small motors do not turn at all below a certain power, they just hum. So whenever the controller asks for any movement, we add a small minimum (`m`, 10 out of 255) so the wheels actually respond.

## 4. Driving with the phone

The robot keeps a **target point**: the place where it should be standing. Normally the target stays still, so the robot stays in place.

When you push the joystick forward, the target point starts moving forward smoothly (it speeds up gently instead of jumping). The robot is always trying to stand on its target point, so it leans forward and follows. Release the joystick and the target slows down and stops, and the robot stops with it.

Turning is simpler: one wheel gets a bit more power and the other a bit less.

If the phone stops sending for half a second (page closed, Wi-Fi lost), the joystick counts as released and the robot stops.

## 5. Auto-trim: finding its own balance

If the balance angle is slightly wrong, something interesting happens when the robot is parked: it settles a few centimetres away from its target point, because the position term (Ke) has to "pull" against the wrong angle all the time.

Auto-trim watches for exactly that. When the joystick has been released for 2 seconds, it nudges the balance angle very slowly in the direction that reduces that pull. After 30 to 60 seconds the pull is gone and the robot stands on its spot. So after a battery swap or adding a small load, you do not have to find the new angle by hand. Press **Save angle** and it is remembered next time.

It only adjusts while parked, so driving around does not confuse it.

## 6. Doing many things at once

The ESP32 has two processor cores, and we use both:

- **Core 1** runs only the balance loop, exactly every 5 ms.
- **Core 0** runs Wi-Fi, the web page and sending messages.

We learned this the hard way: in an early version, sending a status message over Bluetooth sometimes took a long time, and while it waited, the motors stayed at full power and the robot fell. Now the balance loop never waits for anything. It drops messages into a queue and keeps going; core 0 sends them when it can.

## 7. Safety

- **Fall detection.** More than 65 degrees from balanced, and the motors switch off. Stand it back up and it starts again by itself.
- **Phone lost.** If the robot hears nothing from the phone for 0.5 s, it stops.
- **Calibration guard.** It refuses to calibrate while it is being moved.
- **STOP button.** It cuts the motors immediately.
