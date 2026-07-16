/*
 * =============================================================================
 *  Config.h  -  Single source of truth for all compile-time configuration.
 * -----------------------------------------------------------------------------
 *  Every pin, every tunable, and every board-specific constant lives here so
 *  that no magic numbers are scattered through the implementation files. To
 *  port the robot to a different chassis or motor driver, this is the only
 *  file you should need to touch.
 * =============================================================================
 */
#pragma once
#include <Arduino.h>

/* ---------------------------------------------------------------- FIELD SETUP
 * These four are determined once, on your specific build, and then left alone.
 * See docs/CALIBRATION.md for how each is found.
 * -------------------------------------------------------------------------- */
namespace cfg {

// Motor direction. If a wheel drives backwards, flip its flag - never rewire.
constexpr bool INVERT_LEFT          = true;
constexpr bool INVERT_RIGHT         = true;

// Sensor ordering. Index 0 must map to the robot's far-left sensor. If the
// left/right sense is mirrored, set this true rather than re-wiring.
constexpr bool REVERSE_SENSOR_ORDER = false;

// Line polarity. AUTO detects it during calibration (see PolarityMode below).
enum PolarityMode : uint8_t { POLARITY_AUTO, POLARITY_LINE_HIGH, POLARITY_LINE_LOW };
constexpr PolarityMode POLARITY_MODE = POLARITY_AUTO;

/* ------------------------------------------------------------------- WI-FI AP
 * The robot hosts its own access point; no home network required. Password
 * must be at least 8 characters.
 * -------------------------------------------------------------------------- */
constexpr char     AP_SSID[]   = "LineBot";
constexpr char     AP_PASS[]   = "linebot123";

/* ---------------------------------------------------------------------- PINS
 * Chosen to avoid: GPIO 6-11 (SPI flash - bricks the board), 0/2/5/12/15
 * (strapping pins), and to keep all five sensors on ADC1 (ADC2 is unusable
 * while Wi-Fi is active). See docs/HARDWARE.md for the full pin rationale.
 * -------------------------------------------------------------------------- */
constexpr uint8_t  SENSOR_COUNT              = 5;
constexpr uint8_t  SENSOR_PINS[SENSOR_COUNT] = { 36, 39, 34, 35, 32 };  // S1..S5, ADC1

constexpr uint8_t  PIN_ENA        = 25;   // L298N ENA - left PWM
constexpr uint8_t  PIN_IN1        = 26;   // L298N IN1 - left dir
constexpr uint8_t  PIN_IN2        = 27;   // L298N IN2 - left dir
constexpr uint8_t  PIN_IN3        = 18;   // L298N IN3 - right dir
constexpr uint8_t  PIN_IN4        = 19;   // L298N IN4 - right dir
constexpr uint8_t  PIN_ENB        = 23;   // L298N ENB - right PWM
constexpr uint8_t  PIN_STATUS_LED = 2;    // on-board LED
constexpr uint8_t  PIN_BUTTON     = 0;    // on-board BOOT button (active low)

/* ----------------------------------------------------------------------- PWM
 * 5 kHz keeps motor whine faint while staying slow enough for the L298N's slow
 * Darlington output stage to switch cleanly. 8-bit -> duty range 0..255.
 * -------------------------------------------------------------------------- */
constexpr uint32_t PWM_FREQ_HZ         = 5000;
constexpr uint8_t  PWM_RESOLUTION_BITS = 8;
constexpr int16_t  PWM_MAX             = 255;

/* ------------------------------------------------------ MOTOR CHARACTERISATION
 * MOTOR_DEADBAND: the duty below which the wheels do not turn at all, measured
 * from the Stage 03 ramp test. Compensated for in Motors::drive() so the
 * controller sees a linear plant.
 * -------------------------------------------------------------------------- */
constexpr int16_t  MOTOR_DEADBAND = 60;

/* ------------------------------------------------------------- SENSOR / VISION
 * ADC_OVERSAMPLE: reads averaged per sample to suppress ADC noise.
 * CAL_MIN_SPAN:   a channel whose calibrated range is below this is treated as
 *                 dead (bad wire or mounted too high) and ignored.
 * POSITION_WEIGHT: the weighted-average positions that turn 5 discrete sensors
 *                 into one continuous error signal in [-2000, +2000].
 * -------------------------------------------------------------------------- */
constexpr uint8_t  ADC_OVERSAMPLE   = 4;
constexpr uint16_t ADC_MAX          = 4095;
constexpr uint16_t NORM_MAX         = 1000;
constexpr uint16_t LINE_PRESENT_MIN = 150;
constexpr int32_t  CAL_MIN_SPAN     = 300;
constexpr int16_t  POSITION_WEIGHT[SENSOR_COUNT] = { -2000, -1000, 0, 1000, 2000 };
constexpr int16_t  POSITION_MAX     = 2000;

/* ---------------------------------------------------------------- CONTROL LOOP
 * Fixed-rate control. CONTROL_PERIOD_MS sets the sample rate the PID controller
 * assumes (dt is folded into the gains). Defaults are the starting point for
 * live tuning; the working gains are set from the dashboard and printed on stop.
 * -------------------------------------------------------------------------- */
constexpr uint32_t CONTROL_PERIOD_MS    = 5;      // 200 Hz
constexpr float    DEFAULT_KP           = 0.09f;
constexpr float    DEFAULT_KD           = 0.80f;
constexpr float    DEFAULT_KI           = 0.00f;
constexpr int16_t  DEFAULT_BASE_SPEED   = 110;
constexpr int16_t  DEFAULT_CORNER_SLOW  = 65;

constexpr int16_t  MAX_SPEED            = 235;    // steering headroom, not cruise speed
constexpr int16_t  MIN_WHEEL_SPEED      = 0;      // 0 = tight arc; negative = pivot (risky)
constexpr int16_t  MIN_BASE_SPEED       = 50;
constexpr int16_t  SEARCH_SPEED         = 100;    // forward speed while recovering a lost line
constexpr float    DERIV_FILTER_ALPHA   = 0.55f;  // EMA smoothing on the derivative term

/* --------------------------------------------------------------------- TIMING */
constexpr uint32_t SERIAL_BAUD           = 115200;
constexpr uint32_t TELEMETRY_PERIOD_MS   = 50;    // 20 Hz push to the browser
constexpr uint32_t CALIBRATE_DURATION_MS = 12000;
constexpr uint32_t ARM_DURATION_MS       = 3000;
constexpr uint32_t LINE_LOST_TIMEOUT_MS  = 1200;
constexpr uint32_t DEBOUNCE_MS           = 40;
constexpr uint32_t LONG_PRESS_MS         = 1500;

}  // namespace cfg
