#include "Sensors.h"
#include <Preferences.h>

namespace Sensors {

static uint8_t  s_pin[cfg::SENSOR_COUNT];
static uint16_t s_raw[cfg::SENSOR_COUNT];
static uint16_t s_norm[cfg::SENSOR_COUNT];
static uint16_t s_calMin[cfg::SENSOR_COUNT];
static uint16_t s_calMax[cfg::SENSOR_COUNT];
static uint32_t s_calSum[cfg::SENSOR_COUNT];
static uint32_t s_calSamples  = 0;
static bool     s_calibrated  = false;
static bool     s_lineHigh    = true;

static int16_t  s_position     = 0;
static int16_t  s_lastGood     = 0;
static bool     s_visible      = false;

static Preferences s_prefs;

// -----------------------------------------------------------------------------
static void resolvePolarity() {
  if (cfg::POLARITY_MODE == cfg::POLARITY_LINE_HIGH) { s_lineHigh = true;  return; }
  if (cfg::POLARITY_MODE == cfg::POLARITY_LINE_LOW)  { s_lineHigh = false; return; }

  // AUTO: during a sweep each sensor spends most of its time over white (the
  // tape is narrow), so the mean sits near the white level. If the mean is
  // below the mid-point, white reads low and the line therefore reads high.
  // Majority vote across channels so one flaky sensor cannot flip the result.
  uint8_t votesHigh = 0, voters = 0;
  for (uint8_t i = 0; i < cfg::SENSOR_COUNT; i++) {
    const int32_t span = (int32_t)s_calMax[i] - (int32_t)s_calMin[i];
    if (span < cfg::CAL_MIN_SPAN || s_calSamples == 0) continue;
    const int32_t mean = (int32_t)(s_calSum[i] / s_calSamples);
    const int32_t mid  = ((int32_t)s_calMin[i] + (int32_t)s_calMax[i]) / 2;
    voters++;
    if (mean < mid) votesHigh++;
  }
  s_lineHigh = (voters > 0) && (votesHigh * 2 > voters);
}

static void computeNormalised() {
  for (uint8_t i = 0; i < cfg::SENSOR_COUNT; i++) {
    const int32_t span = (int32_t)s_calMax[i] - (int32_t)s_calMin[i];
    if (span < cfg::CAL_MIN_SPAN) { s_norm[i] = 0; continue; }   // dead channel
    int32_t v = ((int32_t)s_raw[i] - (int32_t)s_calMin[i]) * (int32_t)cfg::NORM_MAX / span;
    if (v < 0) v = 0;
    if (v > (int32_t)cfg::NORM_MAX) v = cfg::NORM_MAX;
    s_norm[i] = s_lineHigh ? (uint16_t)v : (uint16_t)((int32_t)cfg::NORM_MAX - v);
  }
}

// -----------------------------------------------------------------------------
bool begin() {
  analogReadResolution(12);
  for (uint8_t i = 0; i < cfg::SENSOR_COUNT; i++) {
    s_pin[i] = cfg::REVERSE_SENSOR_ORDER ? cfg::SENSOR_PINS[cfg::SENSOR_COUNT - 1 - i]
                                         : cfg::SENSOR_PINS[i];
  }

  s_prefs.begin("linebot", true);   // read-only
  const bool ok = (s_prefs.getBytesLength("calmin") == sizeof(s_calMin)) &&
                  (s_prefs.getBytesLength("calmax") == sizeof(s_calMax));
  if (ok) {
    s_prefs.getBytes("calmin", s_calMin, sizeof(s_calMin));
    s_prefs.getBytes("calmax", s_calMax, sizeof(s_calMax));
    s_lineHigh = (s_prefs.getUChar("polhigh", 1) != 0);
  }
  s_prefs.end();

  s_calibrated = ok;
  return ok;
}

void read() {
  for (uint8_t i = 0; i < cfg::SENSOR_COUNT; i++) {
    uint32_t sum = 0;
    for (uint8_t s = 0; s < cfg::ADC_OVERSAMPLE; s++) sum += (uint32_t)analogRead(s_pin[i]);
    s_raw[i] = (uint16_t)(sum / cfg::ADC_OVERSAMPLE);
  }
}

void calibrationBegin() {
  for (uint8_t i = 0; i < cfg::SENSOR_COUNT; i++) {
    s_calMin[i] = cfg::ADC_MAX; s_calMax[i] = 0; s_calSum[i] = 0;
  }
  s_calSamples = 0;
}

void calibrationSample() {
  for (uint8_t i = 0; i < cfg::SENSOR_COUNT; i++) {
    if (s_raw[i] < s_calMin[i]) s_calMin[i] = s_raw[i];
    if (s_raw[i] > s_calMax[i]) s_calMax[i] = s_raw[i];
    s_calSum[i] += s_raw[i];
  }
  s_calSamples++;
}

void calibrationFinish() {
  resolvePolarity();
  s_prefs.begin("linebot", false);   // read/write
  s_prefs.putBytes("calmin", s_calMin, sizeof(s_calMin));
  s_prefs.putBytes("calmax", s_calMax, sizeof(s_calMax));
  s_prefs.putUChar("polhigh", s_lineHigh ? 1 : 0);
  s_prefs.end();
  s_calibrated = true;
}

bool isCalibrated() { return s_calibrated; }

// Weighted average: position = sum(norm[i] * weight[i]) / sum(norm[i]). This is
// what turns five discrete sensors into one continuous error signal - when the
// line straddles two sensors the result lands between their weights.
void computePosition() {
  computeNormalised();
  int32_t weighted = 0, total = 0;
  for (uint8_t i = 0; i < cfg::SENSOR_COUNT; i++) {
    weighted += (int32_t)s_norm[i] * (int32_t)cfg::POSITION_WEIGHT[i];
    total    += (int32_t)s_norm[i];
  }
  if (total < (int32_t)cfg::LINE_PRESENT_MIN) {
    s_visible  = false;
    s_position = s_lastGood;         // hold last heading when the line vanishes
    return;
  }
  s_visible  = true;
  s_position = (int16_t)(weighted / total);
  s_lastGood = s_position;
}

int16_t  position()         { return s_position; }
bool     lineVisible()      { return s_visible; }
int16_t  lastGoodPosition() { return s_lastGood; }
uint16_t normalised(uint8_t i) { return (i < cfg::SENSOR_COUNT) ? s_norm[i] : 0; }

}  // namespace Sensors
