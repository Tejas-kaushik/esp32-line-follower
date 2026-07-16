/*
 * =============================================================================
 *  Controller.h  -  PD(+I) line-tracking controller with adaptive speed.
 * -----------------------------------------------------------------------------
 *  Consumes the fused line position from Sensors and produces two wheel
 *  commands. Implements:
 *    - proportional + filtered-derivative control (integral available, off by
 *      default),
 *    - corner slowdown: base speed scales down with |error| so the robot runs
 *      fast on straights and throttles itself into turns (a feedforward term),
 *    - lost-line recovery: steer hard toward the last-seen side for a limited
 *      time before signalling a stop.
 *
 *  Gains are live-tunable (setGains) so they can be adjusted from the dashboard
 *  without reflashing. The controller is pure logic - it calls Motors::drive()
 *  but owns no hardware itself.
 * =============================================================================
 */
#pragma once
#include <Arduino.h>

namespace Controller {

void begin();

// Update the live gains (called when the dashboard moves a slider).
void setGains(float kp, float kd, float ki, int16_t baseSpeed, int16_t cornerSlow);

// Reset integrator / derivative history. Call on every RUN entry.
void reset();

// One control step. Returns true normally; returns false to request a STOP
// (line lost beyond the recovery timeout). nowMs is the shared millisecond clock.
bool update(uint32_t nowMs);

// --- Telemetry snapshot from the most recent update() -------------------------
int16_t pTerm();
int16_t dTerm();
int16_t correction();
int16_t leftCmd();
int16_t rightCmd();
int16_t activeBase();

}  // namespace Controller
