# Build journal

What went wrong, how we found out, and what we changed. Written so the next person building one can skip our mistakes.

---

## November 2026

### 1. First code: it ran away in one direction

**Problem.** The first version used a "cascade" controller: the wheel position and speed shifted the target angle, and a PID loop chased that angle. As soon as the robot leaned a little, it leaned a lot, then drove off to one side and fell.

**Cause.** Three things at once:
- the speed and position gains were in raw encoder ticks, so their size made no physical sense;
- the sign of the target-angle correction was reversed, so it pushed the robot further away instead of back;
- a heavy smoothing filter (70% old value) on the wheel speed added delay.

**Fix.** Rewrote it as one "parallel" controller (`Kp`, `Kd`, `Kv`, `Ke` all added together) with physical units: degrees, rad/s and metres.

### 2. Encoders: off, then backwards

**Problem.** It still drove off in one direction for about 3 seconds and fell.

**Cause.** The ticks-per-turn setting was 0, so the encoders were effectively switched off. After setting it, the counts went **down** when the motors were given positive power, so the position feedback pushed the wrong way.

**Fix.** Flipped the encoder direction constants, then measured the ticks per wheel turn properly: turn a wheel 10 times by hand and divide. Result: **358**. (Our first attempts gave 388 and 444 for the two wheels, so we re-measured more carefully.)

### 3. Shaking back and forth, then buzzing

**Problem.** It balanced, but rocked back and forth, worse after being pushed. More derivative (Kd) fixed the rocking but made the motors jitter.

**Lesson.** Kd damps the rocking but also amplifies sensor noise. There is a sweet spot (we found it properly later, in step 7).

### 4. It died when the USB cable was unplugged

**Problem.** It worked on USB, but switched off on battery, even with the battery at about 80%.

**Cause.** The wire from the LM2596 output to the ESP32's VIN had come loose; USB had been powering the ESP32 all along.

**Rule since then.** Never connect USB and the LM2596 to the ESP32 at the same time: unplug the LM2596 output from VIN before uploading.

### 5. Wireless tuning, and the robot that froze

We added Bluetooth so we could change gains without re-uploading. iPhones cannot see "classic" Bluetooth serial devices, so we used a laptop (the outgoing COM port; the incoming one does not work).

**Problem.** Sometimes the robot suddenly drove at full power (PWM 255) and the speed and position readings stopped changing.

**Cause.** Sending a status message over Bluetooth can *block* when the link is busy. While it waited, the control loop did not run, and the motors kept their last command.

**Fix.** The control loop now only drops messages into a queue. A separate task on the ESP32's other core sends them. If the queue is full, the message is thrown away; the control loop never waits. If the loop ever falls more than 50 ms behind, it restarts its timing instead of trying to catch up.

### 6. "MPU6050 not found" and a 22-degree mystery

**Problem 1.** Sometimes the sensor was not detected at start-up. A full power cycle fixed it: the I2C bus can get stuck if the ESP32 resets in the middle of a transfer.

**Problem 2.** After one restart, standing upright read as +22 deg; after another, -22 deg.

**Cause.** The gyroscope is calibrated at start-up by averaging its reading while the robot is still. We had switched it on while holding or moving it, so the "zero" was wrong and the angle drifted.

**Fix.** Calibration now checks that the readings are steady and repeats until the robot is still.

### 7. Tuning with numbers instead of feelings

We added a measurement command (`u15`) that records 200 samples per second for 15 seconds and reports sway, average motor power and how often the motors reverse. Then we swept the gains one at a time, with an AI assistant (Claude) operating the laptop's Serial Monitor so changes and measurements could run back to back.

The biggest win was **lowering Kd from 2 to 1.2**: lean sway dropped from 0.75 to 0.41 deg and average motor power from 62 to 30. Full table: [TUNING.md](TUNING.md).

During tuning, the old battery ran flat and we swapped in a fresh one. The balance angle moved from about -7 deg to about -1.5 deg, because the weight had shifted. Re-finding it by hand each time was annoying, which led to step 8.

---

## December 2026

### 8. Phone control over Wi-Fi + auto-trim

We replaced Bluetooth with Wi-Fi: the ESP32 creates its own network and serves a web page with a joystick, so any phone (including iPhone) can drive it, with no app.

**Driving.** Pushing the joystick moves a *target point* forward smoothly; the robot follows it. Before trying it on the robot we tested the idea in a simple Python simulation:
- feeding the full target speed into the speed term was unreliable, especially at higher speeds;
- leaving it out made it coast 10 to 20 cm after you let go;
- using **half** of it was the best of both: stable in nearly every simulated case and stopping within a few centimetres.

**Safety.** If the phone stops sending for 0.5 s (page closed, out of range), the robot stops.

**Auto-trim.** When parked, the robot slowly adjusts its balance angle until nothing pulls it away from its spot. In simulation it corrected a 2-degree error within 30 to 60 seconds. The learned angle can be saved to flash memory.

### 9. Carrying things

**Problem.** With an object on top, the robot started swinging back and forth while driving.

**Analysis.** A higher centre of mass and a slower motor response lower the limit for Kv. Kv 30 was already close to its limit (step 7), so the extra weight pushed it over. In simulation, **Kv 22 with Kd 2** was stable both with and without a load.

**What did not work.** We tried an automatic "swing guard" that lowers Kv when it detects swinging. In simulation it reacted too late: with a heavy load the swings grow into a fall within 2 to 5 seconds. Truly adaptive gains need a model of the robot; that is on the roadmap.

### 10. Clean-up and this repository

- Split the firmware into `config.h` (settings), `web_page.h` (phone page) and the main program, with comments written for non-engineers.
- Checked that the cleaned-up firmware gives exactly the same motor commands as the version we tested on the robot, by running both on the same recorded inputs.
- Redesigned the phone page: live lean and motor power, speed and turn sliders, a tuning panel, a console, and keyboard driving on laptops.
