/*
 * =============================================================================
 *  Sensors.h  -  5-channel IR array: acquisition, calibration, line fusion.
 * -----------------------------------------------------------------------------
 *  Owns the raw ADC reads, per-channel min/max calibration (persisted to NVS
 *  flash so it survives power-off), automatic line-polarity detection, and the
 *  weighted-average fusion that produces a single continuous line-position
 *  error. Calibration data lives here; the controller only consumes position().
 * =============================================================================
 */
#pragma once
#include <Arduino.h>
#include "Config.h"

namespace Sensors {

// Resolve pin ordering and load any stored calibration from flash.
// Returns true if a valid calibration was found. Call once from setup().
bool begin();

// Sample all channels (with oversampling). Call once per control tick.
void read();

// --- Calibration --------------------------------------------------------------
void calibrationBegin();     // reset accumulators, enter calibration
void calibrationSample();    // fold the latest read() into min/max (call each tick)
void calibrationFinish();    // resolve polarity, persist to flash, mark calibrated
bool isCalibrated();

// --- Fused output (valid after read() + a completed calibration) --------------
void    computePosition();       // run the weighted-average fusion
int16_t position();              // -2000..+2000, 0 = centred
bool    lineVisible();           // false when no channel sees the line
int16_t lastGoodPosition();      // most recent position while the line was visible

// --- Telemetry access ---------------------------------------------------------
uint16_t normalised(uint8_t i);  // per-channel 0..1000 (1000 = fully on line)

}  // namespace Sensors
