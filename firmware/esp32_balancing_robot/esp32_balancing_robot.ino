// =====================================================================
//  ESP32 Self-Balancing Robot
//  Two wheels, one ESP32, controlled from a phone over Wi-Fi.
//
//  Hardware: ESP32 WROOM-32, TB6612FNG motor driver, MPU6050 tilt sensor,
//            2x N20 gear motors with encoders, 2x 18650 batteries.
//
//  How to use:
//   1. Switch the robot on while it LIES STILL for 5 seconds (gyro calibration).
//   2. On your phone or laptop, join the Wi-Fi "RobotBalancing" (password robot1234).
//   3. Open http://192.168.4.1 in a browser.
//   4. Stand the robot up. It balances by itself; drive it with the joystick.
//
//  The idea in one sentence: 200 times per second the robot measures how far
//  it is leaning and drives its wheels under itself to catch the fall.
//  See docs/HOW_IT_WORKS.md for a plain-language explanation.
//
//  Settings (pins, directions, gains) live in config.h.
//  The phone page lives in web_page.h.
// =====================================================================

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>          // included with the ESP32 board package
#include <WebServer.h>     // included with the ESP32 board package
#include <Preferences.h>   // stores the learned balance angle in flash

#include "config.h"
#include "web_page.h"

// =====================================================================
//  Live settings (start from config.h, can be changed from the phone)
// =====================================================================
float Kp = DEFAULT_KP;
float Ki = DEFAULT_KI;
float Kd = DEFAULT_KD;
float Kv = DEFAULT_KV;
float Ke = DEFAULT_KE;
float balanceAngle = DEFAULT_BALANCE_ANGLE;  // "t" in the commands
int   minPower     = DEFAULT_MIN_POWER;      // "m" in the commands
int   ticksPerWheelTurn = TICKS_PER_WHEEL_TURN;

float maxSpeed  = DEFAULT_MAX_SPEED;
float maxTurn   = DEFAULT_MAX_TURN;
bool  autoTrim  = DEFAULT_AUTO_TRIM;
float trimRate  = DEFAULT_TRIM_RATE;

// =====================================================================
//  Robot state
// =====================================================================
const float DT         = LOOP_PERIOD_US / 1000000.0;   // seconds per control step
const float ENCODER_DT = ENCODER_EVERY_N_LOOPS * DT;   // seconds between speed readings
const uint8_t MPU_ADDRESS = 0x68;

float gyroOffset   = 0;     // gyro reading when the robot is still (measured at start-up)
float tiltDeg      = 0;     // how far the robot leans, in degrees
float tiltRateDps  = 0;     // how fast it is tipping, in degrees per second
float tiltIntegral = 0;

volatile long leftTicks  = 0;   // counted by interrupts
volatile long rightTicks = 0;
long  lastLeftTicks  = 0, lastRightTicks = 0;
float positionTicks  = 0;
float wheelSpeed     = 0;   // rad/s, average of both wheels
float positionM      = 0;   // metres travelled since the robot stood up

float targetSpeed    = 0;   // m/s, smoothed joystick speed
float targetPosition = 0;   // m, where the robot should be right now
float turnPower      = 0;   // PWM difference between the wheels, smoothed
float idleTime       = 0;   // seconds since the joystick was released

int  motorPower      = 0;   // last PWM sent (before turning), -255 .. 255
bool motorsEnabled   = true;
bool hasFallen       = true;   // start as "fallen" until the robot is stood up
bool usbStatusOn     = false;  // periodic status over USB (command c)

unsigned long lastLoopUs   = 0;
unsigned long lastStatusMs = 0;
int encoderLoopCounter     = 0;

// Joystick, written by the web task and read by the control loop
volatile float joystickX = 0, joystickY = 0;   // -1 .. 1
volatile unsigned long lastJoystickMs = 0;

WebServer   server(80);
Preferences storage;
String usbCommand = "";

// =====================================================================
//  1. Wheel encoders (interrupts)
//  Each pulse on channel A means the wheel moved a little.
//  Channel B tells us which way.
// =====================================================================
void IRAM_ATTR onLeftEncoder() {
  if (digitalRead(PIN_ENC_LEFT_B)) leftTicks += LEFT_ENCODER_DIR;
  else                             leftTicks -= LEFT_ENCODER_DIR;
}

void IRAM_ATTR onRightEncoder() {
  if (digitalRead(PIN_ENC_RIGHT_B)) rightTicks += RIGHT_ENCODER_DIR;
  else                              rightTicks -= RIGHT_ENCODER_DIR;
}

// =====================================================================
//  2. MPU6050 tilt sensor
// =====================================================================
void writeMpuRegister(byte reg, byte value) {
  Wire.beginTransmission(MPU_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

// Reads the two accelerometer axes we need and the gyro axis we tip around
void readMpu(int16_t &accY, int16_t &accZ, int16_t &gyroX) {
  Wire.beginTransmission(MPU_ADDRESS);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADDRESS, (uint8_t)14, (uint8_t)true);

  Wire.read(); Wire.read();                 // accel X (unused)
  accY  = Wire.read() << 8 | Wire.read();
  accZ  = Wire.read() << 8 | Wire.read();
  Wire.read(); Wire.read();                 // temperature (unused)
  gyroX = Wire.read() << 8 | Wire.read();
}

// =====================================================================
//  3. Motors
// =====================================================================
void setMotor(int power, int dir, int pinPwm, int pinIn1, int pinIn2) {
  power *= dir;
  bool forward = power >= 0;
  digitalWrite(pinIn1, forward);
  digitalWrite(pinIn2, !forward);
  analogWrite(pinPwm, constrain(abs(power), 0, 255));
}

void setLeftMotor(int power)  { setMotor(power, LEFT_MOTOR_DIR,  PIN_LEFT_PWM,  PIN_LEFT_IN1,  PIN_LEFT_IN2); }
void setRightMotor(int power) { setMotor(power, RIGHT_MOTOR_DIR, PIN_RIGHT_PWM, PIN_RIGHT_IN1, PIN_RIGHT_IN2); }
void stopMotors()             { setLeftMotor(0); setRightMotor(0); }

// =====================================================================
//  4. Sending text without slowing down the control loop
//  The control loop never waits for Wi-Fi or USB. It drops messages into
//  a queue, and a separate task on the other CPU core sends them.
// =====================================================================
const int MESSAGE_LENGTH = 128;
QueueHandle_t     messageQueue;
QueueHandle_t     commandQueue;   // commands typed on the phone page
SemaphoreHandle_t webLogLock;
String webLog = "";               // text waiting to be shown on the phone page

void messageTask(void *param) {
  char text[MESSAGE_LENGTH];
  for (;;) {
    if (xQueueReceive(messageQueue, text, portMAX_DELAY) == pdTRUE) {
      Serial.print(text);
      if (xSemaphoreTake(webLogLock, 20 / portTICK_PERIOD_MS) == pdTRUE) {
        webLog += text;
        if (webLog.length() > 2000) webLog.remove(0, webLog.length() - 2000);
        xSemaphoreGive(webLogLock);
      }
    }
  }
}

void sendMessage(const char *text) {
  char copy[MESSAGE_LENGTH];
  strncpy(copy, text, MESSAGE_LENGTH - 1);
  copy[MESSAGE_LENGTH - 1] = '\0';
  xQueueSend(messageQueue, copy, 0);   // 0 = never wait; if the queue is full, drop it
}

// =====================================================================
//  5. Stillness measurement (command u)
//  Records 200 samples per second and reports how much the robot sways.
// =====================================================================
struct Measurement {
  bool running = false;
  unsigned long startMs = 0, durationMs = 15000;
  double sumTilt = 0, sumTilt2 = 0, sumPos = 0, sumPos2 = 0, sumPower = 0;
  float minPos = 0, maxPos = 0;
  long samples = 0, directionChanges = 0;
  int lastPower = 0;
} meas;

void startMeasurement(float seconds) {
  meas = Measurement();
  meas.durationMs = (seconds > 0 ? seconds : 15) * 1000;
  meas.minPos = 1e9;
  meas.maxPos = -1e9;
  meas.startMs = millis();
  meas.running = true;
  sendMessage("MEASURE started\n");
}

void reportMeasurement(bool failed) {
  meas.running = false;
  char text[MESSAGE_LENGTH];
  if (failed || meas.samples < 100) {
    snprintf(text, sizeof(text), "MEASURE FAILED (fell) after %.1f s\n",
             (millis() - meas.startMs) / 1000.0);
    sendMessage(text);
    return;
  }
  double n = meas.samples;
  double avgTilt = meas.sumTilt / n, avgPos = meas.sumPos / n;
  double swayTilt = sqrt(max(0.0, meas.sumTilt2 / n - avgTilt * avgTilt));
  double swayPos  = sqrt(max(0.0, meas.sumPos2 / n - avgPos * avgPos));
  snprintf(text, sizeof(text),
           "MEASURE tilt %.2f sway %.3f deg | pos %.1f sway %.2f range %.1f cm | "
           "power %.0f flips/s %.1f\n",
           avgTilt, swayTilt, avgPos, swayPos, meas.maxPos - meas.minPos,
           meas.sumPower / n, meas.directionChanges / (n * DT));
  sendMessage(text);
}

void updateMeasurement() {
  if (!meas.running) return;
  if (hasFallen || !motorsEnabled) { reportMeasurement(true); return; }

  float posCm = positionM * 100.0;
  meas.sumTilt  += tiltDeg;  meas.sumTilt2 += (double)tiltDeg * tiltDeg;
  meas.sumPos   += posCm;    meas.sumPos2  += (double)posCm * posCm;
  meas.sumPower += abs(motorPower);
  if (posCm < meas.minPos) meas.minPos = posCm;
  if (posCm > meas.maxPos) meas.maxPos = posCm;
  if ((long)motorPower * meas.lastPower < 0) meas.directionChanges++;
  if (motorPower != 0) meas.lastPower = motorPower;
  meas.samples++;
  if (millis() - meas.startMs >= meas.durationMs) reportMeasurement(false);
}

// =====================================================================
//  6. Commands (from USB serial or the phone page)
//  One letter + a number, for example  p48  d1.2  t-2  u15
// =====================================================================
void resetPosition() {
  leftTicks = 0;
  rightTicks = 0;
  lastLeftTicks = 0;
  lastRightTicks = 0;
  positionTicks = 0;
  positionM = 0;
  targetPosition = 0;
  wheelSpeed = 0;
}

void saveBalanceAngle() {
  storage.begin("robot", false);
  storage.putFloat("t", balanceAngle);
  storage.end();
  char text[MESSAGE_LENGTH];
  snprintf(text, sizeof(text), "Balance angle %.2f SAVED (used again after power-on)\n", balanceAngle);
  sendMessage(text);
}

void printSettings() {
  char text[MESSAGE_LENGTH];
  snprintf(text, sizeof(text), "Kp=%.2f Ki=%.2f Kd=%.2f Kv=%.1f Ke=%.0f t=%.2f m=%d %s\n",
           Kp, Ki, Kd, Kv, Ke, balanceAngle, minPower, motorsEnabled ? "ON" : "STOPPED");
  sendMessage(text);
  snprintf(text, sizeof(text), "maxSpeed=%.2f m/s turn=%.0f autoTrim=%s trimRate=%.1f N=%d\n",
           maxSpeed, maxTurn, autoTrim ? "ON" : "OFF", trimRate, ticksPerWheelTurn);
  sendMessage(text);
}

void printHelp() {
  sendMessage("Gains: p i d v e (Kp Ki Kd Kv Ke), t (balance angle), m (min power)\n");
  sendMessage("Drive: s (max speed m/s), b (turn power), a (auto-trim on/off), l (trim rate), w (save t)\n");
  sendMessage("Other: g (go), q (stop), u (measure 15 s), n (ticks/turn), z (zero position), c (USB status), ? (settings)\n");
}

void runCommand(String command) {
  command.trim();
  if (command.length() == 0) return;

  char letter = command.charAt(0);
  float value = command.substring(1).toFloat();

  switch (letter) {
    case 'p': Kp = value; break;
    case 'i': Ki = value; tiltIntegral = 0; break;
    case 'd': Kd = value; break;
    case 'v': Kv = value; break;
    case 'e': Ke = value; positionTicks = 0; positionM = 0; targetPosition = 0; break;
    case 't': balanceAngle = value; break;
    case 'm': minPower = (int)value; break;
    case 'n': ticksPerWheelTurn = (int)value; resetPosition(); break;
    case 'z': resetPosition(); break;
    case 's': maxSpeed = constrain(value, 0.0, 0.40); break;
    case 'b': maxTurn = constrain(value, 0.0, 150.0); break;
    case 'a':                                    // a = toggle, a1 = on, a0 = off
      if (command.length() > 1) autoTrim = (value != 0);
      else autoTrim = !autoTrim;
      break;
    case 'l': trimRate = constrain(value, 0.0, 20.0); break;
    case 'w': saveBalanceAngle(); return;
    case 'g': motorsEnabled = true; tiltIntegral = 0; break;
    case 'q': motorsEnabled = false; stopMotors(); break;
    case 'c': usbStatusOn = !usbStatusOn; break;
    case 'u': startMeasurement(value); return;
    case 'h': printHelp(); return;
    case '?': break;
    default:
      sendMessage("Unknown command. Type h for help\n");
      return;
  }
  printSettings();
}

void readCommands() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      runCommand(usbCommand);
      usbCommand = "";
    } else if (usbCommand.length() < 30) {
      usbCommand += c;
    }
  }
  char buffer[32];
  while (xQueueReceive(commandQueue, buffer, 0) == pdTRUE) {
    runCommand(String(buffer));
  }
}

// =====================================================================
//  7. Web server (runs on CPU core 0, the control loop runs on core 1)
// =====================================================================
const char *stateName() {
  if (hasFallen) return "FALLEN";
  return motorsEnabled ? "BALANCING" : "STOPPED";
}

void handleRoot() {
  server.send(200, "text/html", CONTROL_PAGE);
}

// The phone sends the joystick 10 times per second; we answer with status + new log lines
void handleJoystick() {
  joystickX = constrain(server.arg("x").toFloat(), -1.0, 1.0);
  joystickY = constrain(server.arg("y").toFloat(), -1.0, 1.0);
  lastJoystickMs = millis();

  char status[192];
  snprintf(status, sizeof(status),
           "%.1f;%.2f;%.1f;%d;%d;%s;%.2f;%.0f;%.2f;%.2f;%.2f;%.1f;%.0f;%d\n",
           tiltDeg, balanceAngle, positionM * 100.0, motorPower, autoTrim ? 1 : 0, stateName(),
           maxSpeed, maxTurn, Kp, Ki, Kd, Kv, Ke, minPower);
  String reply = status;
  if (xSemaphoreTake(webLogLock, 20 / portTICK_PERIOD_MS) == pdTRUE) {
    reply += webLog;
    webLog = "";
    xSemaphoreGive(webLogLock);
  }
  server.send(200, "text/plain", reply);
}

void handleCommand() {
  char buffer[32];
  strncpy(buffer, server.arg("k").c_str(), sizeof(buffer) - 1);
  buffer[sizeof(buffer) - 1] = '\0';
  xQueueSend(commandQueue, buffer, 0);
  server.send(200, "text/plain", "ok");
}

void webTask(void *param) {
  for (;;) {
    server.handleClient();
    vTaskDelay(1);
  }
}

void startWiFi() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(WIFI_NAME, WIFI_PASSWORD);
  WiFi.setSleep(false);                 // faster replies
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // lower power = less current, still covers a room
  server.on("/", handleRoot);
  server.on("/j", handleJoystick);
  server.on("/c", handleCommand);
  server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
  server.begin();
  xTaskCreatePinnedToCore(webTask, "web", 8192, NULL, 1, NULL, 0);
  Serial.print("Wi-Fi ready: ");
  Serial.print(WIFI_NAME);
  Serial.print("  open http://");
  Serial.println(WiFi.softAPIP().toString());
}

// =====================================================================
//  8. Start-up
// =====================================================================
void calibrateGyro() {
  // Average the gyro for 1.5 s. If the robot moved, try again:
  // calibrating while moving would make the robot think it is always tipping.
  while (true) {
    Serial.println("Calibrating. Keep the robot STILL...");
    long total = 0;
    int16_t lowest = 32767, highest = -32768;
    for (int i = 0; i < 500; i++) {
      int16_t accY, accZ, gyroX;
      readMpu(accY, accZ, gyroX);
      total += gyroX;
      if (gyroX < lowest)  lowest = gyroX;
      if (gyroX > highest) highest = gyroX;
      delay(3);
    }
    if (highest - lowest < 400) {          // less than about 3 degrees/second of wobble
      gyroOffset = total / 500.0;
      Serial.println("Calibration OK.");
      sendMessage("Calibration OK. Stand the robot up.\n");
      return;
    }
    Serial.println("CALIBRATION FAILED, the robot moved. Retrying...");
    sendMessage("CALIBRATION FAILED, the robot moved. Retrying...\n");
    delay(500);
  }
}

void loadSavedBalanceAngle() {
  storage.begin("robot", true);
  float saved = storage.getFloat("t", NAN);
  storage.end();
  if (!isnan(saved) && fabs(saved - DEFAULT_BALANCE_ANGLE) <= TRIM_LIMIT_DEG) {
    balanceAngle = saved;
    Serial.print("Balance angle loaded from memory: ");
    Serial.println(balanceAngle);
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  messageQueue = xQueueCreate(20, MESSAGE_LENGTH);
  commandQueue = xQueueCreate(10, 32);
  webLogLock   = xSemaphoreCreateMutex();
  webLog.reserve(2100);
  xTaskCreatePinnedToCore(messageTask, "messages", 4096, NULL, 1, NULL, 0);

  pinMode(PIN_LEFT_IN1, OUTPUT);  pinMode(PIN_LEFT_IN2, OUTPUT);
  pinMode(PIN_RIGHT_IN1, OUTPUT); pinMode(PIN_RIGHT_IN2, OUTPUT);
  pinMode(PIN_DRIVER_ON, OUTPUT);
  digitalWrite(PIN_DRIVER_ON, HIGH);
  stopMotors();

  loadSavedBalanceAngle();
  startWiFi();

  pinMode(PIN_ENC_LEFT_A, INPUT_PULLUP);
  pinMode(PIN_ENC_LEFT_B, INPUT_PULLUP);
  pinMode(PIN_ENC_RIGHT_A, INPUT_PULLUP);
  pinMode(PIN_ENC_RIGHT_B, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_LEFT_A), onLeftEncoder, RISING);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_RIGHT_A), onRightEncoder, RISING);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.beginTransmission(MPU_ADDRESS);
  if (Wire.endTransmission() != 0) {
    Serial.println("MPU6050 NOT FOUND. Check SDA, SCL, 3V3 and GND.");
    sendMessage("MPU6050 NOT FOUND. Check the wiring, then switch the robot off and on.\n");
    while (true) delay(1000);
  }
  Serial.println("MPU6050 found.");
  writeMpuRegister(0x6B, 0);   // wake up
  writeMpuRegister(0x1A, 3);   // built-in low-pass filter (~44 Hz)
  delay(100);

  calibrateGyro();

  int16_t accY, accZ, gyroX;
  readMpu(accY, accZ, gyroX);
  tiltDeg = atan2(accY, accZ) * 180.0 / PI;   // starting angle from gravity
  resetPosition();

  Serial.println("Ready. Stand the robot up to start.");
  printHelp();
  printSettings();
  lastLoopUs = micros();
}

// =====================================================================
//  9. The control loop, step by step
// =====================================================================

// Step 1: how far are we leaning?
// The gyro is fast but slowly drifts; the accelerometer knows where "down" is
// but is noisy. Mixing 99% gyro + 1% accelerometer gives the best of both
// (a "complementary filter").
void updateTilt() {
  int16_t accY, accZ, gyroX;
  readMpu(accY, accZ, gyroX);
  float accelAngle = atan2(accY, accZ) * 180.0 / PI;
  tiltRateDps = (gyroX - gyroOffset) / 131.0;   // 131 = sensor units per degree/second
  tiltDeg = 0.99 * (tiltDeg + tiltRateDps * DT) + 0.01 * accelAngle;
}

// Step 2: how far and how fast have the wheels moved? (every 50 ms)
void updateWheels() {
  encoderLoopCounter++;
  if (encoderLoopCounter < ENCODER_EVERY_N_LOOPS) return;
  encoderLoopCounter = 0;

  long left = leftTicks;
  long right = rightTicks;
  float movedTicks = ((left - lastLeftTicks) + (right - lastRightTicks)) / 2.0;
  lastLeftTicks = left;
  lastRightTicks = right;
  positionTicks += movedTicks;

  if (ticksPerWheelTurn > 0) {
    wheelSpeed = movedTicks / ticksPerWheelTurn * 2.0 * PI / ENCODER_DT;            // rad/s
    positionM  = positionTicks / ticksPerWheelTurn * 2.0 * PI * WHEEL_RADIUS_M;     // metres
  } else {
    wheelSpeed = 0;
    positionM = 0;
  }
}

// Step 3: did we fall over, or were we just stood back up?
void updateFallDetection() {
  float offBalance = fabs(tiltDeg - balanceAngle);
  if (offBalance > FALL_ANGLE_DEG) hasFallen = true;

  if (hasFallen && offBalance < STANDUP_ANGLE_DEG) {
    hasFallen = false;
    tiltIntegral = 0;
    positionTicks = 0;
    positionM = 0;
    targetPosition = 0;
    wheelSpeed = 0;
  }
}

// Step 4: turn the joystick into a smooth "how fast" and "how much to turn"
void updateJoystickTargets(float &joyX, float &joyY) {
  joyX = joystickX;
  joyY = joystickY;
  if (millis() - lastJoystickMs > JOYSTICK_TIMEOUT_MS) { joyX = 0; joyY = 0; }  // phone lost = stop

  float wantedSpeed = FORWARD_DIR * joyY * maxSpeed;
  float speedStep = ACCELERATION * DT;
  targetSpeed += constrain(wantedSpeed - targetSpeed, -speedStep, speedStep);

  float wantedTurn = TURN_DIR * joyX * maxTurn;
  float turnStep = maxTurn * 2.0 * DT;                      // 0 to full turn in 0.5 s
  turnPower += constrain(wantedTurn - turnPower, -turnStep, turnStep);
}

// Step 5: the balance controller
void runBalanceController(float joyX, float joyY) {
  if (hasFallen || !motorsEnabled) {
    stopMotors();
    motorPower = 0;
    targetSpeed = 0;            // so the robot does not run off when stood up again
    turnPower = 0;
    targetPosition = positionM;
    idleTime = 0;
    return;
  }

  // Driving: the point where the robot should be moves along with the joystick
  targetPosition += targetSpeed * DT;
  targetPosition = constrain(targetPosition, positionM - MAX_TARGET_LEAD_M, positionM + MAX_TARGET_LEAD_M);

  float positionError = positionM - targetPosition;
  float speedError    = wheelSpeed - SPEED_TARGET_SHARE * targetSpeed / WHEEL_RADIUS_M;

  // Auto-trim: while parked, slowly adjust the balance angle until nothing
  // keeps pulling the robot away from its spot (e.g. after a battery swap)
  bool joystickReleased = fabs(joyX) < 0.01 && fabs(joyY) < 0.01 && fabs(targetSpeed) < 0.005;
  idleTime = joystickReleased ? idleTime + DT : 0;
  if (autoTrim && idleTime > TRIM_DELAY_S) {
    balanceAngle += -CONTROL_DIR * trimRate * constrain(positionError, -0.05, 0.05) * DT;
    balanceAngle = constrain(balanceAngle, DEFAULT_BALANCE_ANGLE - TRIM_LIMIT_DEG,
                                           DEFAULT_BALANCE_ANGLE + TRIM_LIMIT_DEG);
  }

  // How far are we from balanced?
  float tiltError = tiltDeg - balanceAngle;
  tiltIntegral += tiltError * DT;
  tiltIntegral = constrain(tiltIntegral, -INTEGRAL_LIMIT, INTEGRAL_LIMIT);

  // The four ingredients:
  //   Kp: lean more  -> drive harder under the lean
  //   Kd: tipping fast -> react before the lean gets big
  //   Kv: wheels rolling -> calm them down
  //   Ke: drifted away -> come back to the target point
  float tiltPart  = Kp * tiltError + Ki * tiltIntegral + Kd * tiltRateDps;
  float wheelPart = Kv * speedError + Ke * positionError;
  float output    = CONTROL_DIR * tiltPart + wheelPart;

  // Motors ignore very small PWM, so add the minimum that actually moves them
  int power = (int)output;
  if (power > 0)      power += minPower;
  else if (power < 0) power -= minPower;
  power = constrain(power, -255, 255);

  motorPower = power;
  setLeftMotor(constrain(power + (int)turnPower, -255, 255));   // turning = one wheel a bit faster
  setRightMotor(constrain(power - (int)turnPower, -255, 255));
}

// Step 6: optional status line over USB, 5 times per second (command c)
void printUsbStatus() {
  if (!usbStatusOn || millis() - lastStatusMs <= 200) return;
  lastStatusMs = millis();
  char text[MESSAGE_LENGTH];
  snprintf(text, sizeof(text), "Tilt:%5.1f t:%5.2f Power:%4d Pos:%5.1fcm Target:%5.1fcm %s\n",
           tiltDeg, balanceAngle, motorPower, positionM * 100.0, targetPosition * 100.0, stateName());
  Serial.print(text);   // USB only, so the phone log is not flooded
}

void loop() {
  readCommands();

  // Run the control steps exactly every 5 ms
  if (micros() - lastLoopUs < LOOP_PERIOD_US) return;
  lastLoopUs += LOOP_PERIOD_US;
  if (micros() - lastLoopUs > 50000) lastLoopUs = micros();   // fell far behind: restart timing

  float joyX, joyY;
  updateTilt();
  updateWheels();
  updateFallDetection();
  updateJoystickTargets(joyX, joyY);
  runBalanceController(joyX, joyY);
  updateMeasurement();
  printUsbStatus();
}
