/*
 * =============================================================================
 *  Motors.h  -  Differential drive over an L298N with hardware PWM.
 * -----------------------------------------------------------------------------
 *  Speed is signed: -255 (full reverse) .. 0 (stop) .. +255 (full forward).
 *  Direction and speed are decoupled - the IN pins choose direction, the EN
 *  pin's PWM duty chops the average voltage. Dead-band compensation and the
 *  per-wheel inversion flags are applied inside drive(); callers work purely
 *  in the signed speed space and never touch a GPIO directly.
 * =============================================================================
 */
#pragma once
#include <Arduino.h>

namespace Motors {

// Configure direction pins and attach the LEDC hardware-PWM channels. Leaves
// both motors stopped and in a defined state. Call once from setup().
void begin();

// Drive both wheels. left/right are signed speeds in [-255, +255]; dead-band
// compensation and inversion are handled internally.
void drive(int16_t left, int16_t right);

// Immediately stop both motors (coast).
void stop();

}  // namespace Motors
