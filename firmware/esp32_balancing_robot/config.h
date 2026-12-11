// =====================================================================
//  config.h - every setting you might want to change, in one place
// =====================================================================
//  If something on YOUR robot moves the wrong way, or your parts are
//  wired differently, this is the only file you should need to edit.
// =====================================================================
#pragma once

// ---------------------------------------------------------------------
//  Wi-Fi: the robot creates its own network (no router needed)
// ---------------------------------------------------------------------
#define WIFI_NAME      "RobotBalancing"
#define WIFI_PASSWORD  "robot1234"        // must be at least 8 characters
// After connecting, open http://192.168.4.1 in a browser.

// ---------------------------------------------------------------------
//  Pins (ESP32 GPIO numbers)
// ---------------------------------------------------------------------
// TB6612FNG motor driver
#define PIN_LEFT_PWM    25   // PWMA - left motor speed
#define PIN_LEFT_IN1    26   // AIN1 - left motor direction
#define PIN_LEFT_IN2    27   // AIN2
#define PIN_RIGHT_PWM   32   // PWMB - right motor speed
#define PIN_RIGHT_IN1   33   // BIN1 - right motor direction
#define PIN_RIGHT_IN2   14   // BIN2
#define PIN_DRIVER_ON   13   // STBY - HIGH = driver enabled

// MPU6050 tilt sensor (I2C)
#define PIN_SDA         21
#define PIN_SCL         22

// Wheel encoders: channel A triggers an interrupt, channel B tells the direction
#define PIN_ENC_LEFT_A  18
#define PIN_ENC_LEFT_B  19
#define PIN_ENC_RIGHT_A 16
#define PIN_ENC_RIGHT_B 17

// ---------------------------------------------------------------------
//  Directions: change 1 <-> -1 if something moves the wrong way
// ---------------------------------------------------------------------
const int LEFT_MOTOR_DIR    =  1;
const int RIGHT_MOTOR_DIR   = -1;
const int LEFT_ENCODER_DIR  = -1;  // encoder ticks must go UP when the motor gets positive power
const int RIGHT_ENCODER_DIR =  1;
const int CONTROL_DIR       = -1;  // links "leaning" to "which way the wheels must drive"
const int FORWARD_DIR       =  1;  // flip if pushing the joystick up drives the robot backwards
const int TURN_DIR          =  1;  // flip if pushing the joystick right turns the robot left

// ---------------------------------------------------------------------
//  Wheels and encoders
// ---------------------------------------------------------------------
const float WHEEL_RADIUS_M        = 0.0215;  // 43 mm diameter wheels
const int   TICKS_PER_WHEEL_TURN  = 358;     // measured by turning a wheel 10 times by hand

// ---------------------------------------------------------------------
//  Controller gains (tuned on our robot, see docs/TUNING.md)
//  All of these can also be changed live from the phone page.
// ---------------------------------------------------------------------
const float DEFAULT_KP = 48.0;    // tilt angle      -> motor power  (PWM per degree)
const float DEFAULT_KI = 0.0;     // tilt over time  -> motor power  (not needed on our robot)
const float DEFAULT_KD = 1.2;     // tilt speed      -> motor power  (PWM per degree/second)
const float DEFAULT_KV = 30.0;    // wheel speed     -> motor power  (PWM per rad/s)
const float DEFAULT_KE = 1000.0;  // wheel position  -> motor power  (PWM per metre)
// Carrying something heavy on top? Kv 22 and Kd 2 were more stable in our simulation.

const float DEFAULT_BALANCE_ANGLE = -2.0;  // sensor reading when the robot is perfectly balanced
const int   DEFAULT_MIN_POWER     = 10;    // smallest PWM that actually turns the motors

// ---------------------------------------------------------------------
//  Driving with the phone joystick
// ---------------------------------------------------------------------
const float DEFAULT_MAX_SPEED   = 0.12;  // m/s at full joystick. Raise slowly (0.15 was safe in simulation)
const float DEFAULT_MAX_TURN    = 40.0;  // extra PWM given to one wheel and taken from the other
const float ACCELERATION        = 0.3;   // m/s per second. Smaller = gentler starts and stops
const float SPEED_TARGET_SHARE  = 0.5;   // 0..1, how much of the wanted speed goes into the speed term
const float MAX_TARGET_LEAD_M   = 0.15;  // the "where to be" point may run at most 15 cm ahead
const unsigned long JOYSTICK_TIMEOUT_MS = 500;  // no message from the phone for 0.5 s = stop

// ---------------------------------------------------------------------
//  Auto-trim: the robot finds its own balance angle while standing still
// ---------------------------------------------------------------------
const bool  DEFAULT_AUTO_TRIM  = true;
const float DEFAULT_TRIM_RATE  = 2.0;   // degrees per (metre x second). Bigger = learns faster
const float TRIM_LIMIT_DEG     = 10.0;  // never move more than 10 degrees from DEFAULT_BALANCE_ANGLE
const float TRIM_DELAY_S       = 2.0;   // start learning 2 s after the joystick is released

// ---------------------------------------------------------------------
//  Safety
// ---------------------------------------------------------------------
const float FALL_ANGLE_DEG     = 65.0;  // further than this from balance = fallen, motors off
const float STANDUP_ANGLE_DEG  = 10.0;  // back within this = upright again, motors on
const float INTEGRAL_LIMIT     = 20.0;

// ---------------------------------------------------------------------
//  Timing
// ---------------------------------------------------------------------
const unsigned long LOOP_PERIOD_US = 5000;  // 200 control updates per second
const int ENCODER_EVERY_N_LOOPS    = 10;    // wheel speed is measured every 50 ms
