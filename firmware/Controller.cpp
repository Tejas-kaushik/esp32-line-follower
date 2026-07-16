#include "Controller.h"
#include "Config.h"
#include "Sensors.h"
#include "Motors.h"

namespace Controller {

static float   s_kp = cfg::DEFAULT_KP, s_kd = cfg::DEFAULT_KD, s_ki = cfg::DEFAULT_KI;
static int16_t s_baseSpeed  = cfg::DEFAULT_BASE_SPEED;
static int16_t s_cornerSlow = cfg::DEFAULT_CORNER_SLOW;

static float   s_integral      = 0.0f;
static float   s_derivFiltered = 0.0f;
static int16_t s_lastError     = 0;
static uint32_t s_lineLostMs   = 0;

// telemetry snapshots
static int16_t s_pTerm = 0, s_dTerm = 0, s_corr = 0, s_left = 0, s_right = 0, s_base = 0;

void begin() { reset(); }

void setGains(float kp, float kd, float ki, int16_t baseSpeed, int16_t cornerSlow) {
  s_kp = kp; s_kd = kd; s_ki = ki;
  s_baseSpeed = baseSpeed; s_cornerSlow = cornerSlow;
}

void reset() {
  s_integral = 0.0f; s_derivFiltered = 0.0f; s_lastError = 0; s_lineLostMs = 0;
  s_pTerm = s_dTerm = s_corr = s_left = s_right = s_base = 0;
}

bool update(uint32_t nowMs) {
  Sensors::computePosition();
  int16_t position  = Sensors::position();
  int16_t baseSpeed = s_baseSpeed;

  if (!Sensors::lineVisible()) {
    if (s_lineLostMs == 0) s_lineLostMs = nowMs;
    if ((nowMs - s_lineLostMs) >= cfg::LINE_LOST_TIMEOUT_MS) return false;   // request STOP

    // Recovery: steer hard toward the side the line was last seen on, at a
    // reduced forward speed, so the robot can swing back onto a sharp corner.
    position  = (Sensors::lastGoodPosition() >= 0) ? cfg::POSITION_MAX : -cfg::POSITION_MAX;
    baseSpeed = cfg::SEARCH_SPEED;
  } else {
    s_lineLostMs = 0;

    // Corner slowdown (feedforward): the further off the line, the slower the
    // base speed. Straight -> full speed; hard corner -> base - cornerSlow.
    const int16_t absErr = (position < 0) ? -position : position;
    baseSpeed = s_baseSpeed - (int16_t)(((int32_t)absErr * s_cornerSlow) / cfg::POSITION_MAX);
    if (baseSpeed < cfg::MIN_BASE_SPEED) baseSpeed = cfg::MIN_BASE_SPEED;
  }

  const int16_t error = position;

  // dt is constant (CONTROL_PERIOD_MS), so it is folded into the gains. The
  // derivative is low-pass filtered because raw ADC noise makes it jumpy, and a
  // jumpy D term makes the robot twitch.
  const float rawDeriv = (float)(error - s_lastError);
  s_derivFiltered = (cfg::DERIV_FILTER_ALPHA * s_derivFiltered) +
                    ((1.0f - cfg::DERIV_FILTER_ALPHA) * rawDeriv);
  s_lastError = error;

  s_integral += (float)error;
  if (s_integral >  10000.0f) s_integral =  10000.0f;   // anti-windup clamp
  if (s_integral < -10000.0f) s_integral = -10000.0f;

  const float pF = s_kp * (float)error;
  const float dF = s_kd * s_derivFiltered;
  const float iF = s_ki * s_integral;
  const int16_t correction = (int16_t)(pF + dF + iF);

  int16_t left  = baseSpeed + correction;
  int16_t right = baseSpeed - correction;

  // Saturation. The lower clamp is MIN_WHEEL_SPEED: at 0 the inner wheel merely
  // stops (tight arc); allowing negative would pivot in place, and a pivoting
  // robot has no forward motion with which to re-acquire the line.
  if (left  >  cfg::MAX_SPEED)       left  = cfg::MAX_SPEED;
  if (left  <  cfg::MIN_WHEEL_SPEED) left  = cfg::MIN_WHEEL_SPEED;
  if (right >  cfg::MAX_SPEED)       right = cfg::MAX_SPEED;
  if (right <  cfg::MIN_WHEEL_SPEED) right = cfg::MIN_WHEEL_SPEED;

  s_pTerm = (int16_t)pF; s_dTerm = (int16_t)dF; s_corr = correction;
  s_left = left; s_right = right; s_base = baseSpeed;

  Motors::drive(left, right);
  return true;
}

int16_t pTerm()      { return s_pTerm; }
int16_t dTerm()      { return s_dTerm; }
int16_t correction() { return s_corr; }
int16_t leftCmd()    { return s_left; }
int16_t rightCmd()   { return s_right; }
int16_t activeBase() { return s_base; }

}  // namespace Controller
