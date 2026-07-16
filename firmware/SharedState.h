/*
 * =============================================================================
 *  SharedState.h  -  The data contract between the two CPU cores.
 * -----------------------------------------------------------------------------
 *  Core 1 runs the real-time control loop; core 0 runs Wi-Fi and the web
 *  server. They communicate ONLY through the single SharedState instance
 *  below, and every access is wrapped in a portMUX critical section (a
 *  spinlock that briefly masks interrupts on the current core).
 *
 *  Why this pattern:
 *    - The critical sections only ever copy a handful of fields, so they last
 *      a few microseconds. The network can never stall the control loop for a
 *      meaningful length of time.
 *    - A plain shared struct without the lock would tear: a multi-word value
 *      could be read half-updated when the other core writes it mid-copy.
 *
 *  Direction of flow is documented per-field: control -> web is telemetry,
 *  web -> control is tuning and commands.
 * =============================================================================
 */
#pragma once
#include <Arduino.h>
#include "Config.h"

enum Command : uint8_t { CMD_NONE, CMD_RUN, CMD_STOP, CMD_CALIBRATE };
enum RobotMode : uint8_t { MODE_IDLE, MODE_CALIBRATE, MODE_ARM, MODE_RUN };

struct SharedState {
  // ---- control task -> web task (telemetry) --------------------------------
  uint16_t norm[cfg::SENSOR_COUNT];   // per-channel normalised reading, 0..1000
  int16_t  linePosition;              // fused error, -2000..+2000
  int16_t  pTerm, dTerm, correction;  // controller term breakdown
  int16_t  leftCmd, rightCmd;         // final wheel commands
  int16_t  activeBase;                // base speed after corner slowdown
  bool     lineVisible;
  bool     calibrated;
  uint8_t  mode;                      // RobotMode
  uint32_t loopHz;                    // measured control-loop frequency

  // ---- web task -> control task (tuning + commands) ------------------------
  float    kp, kd, ki;
  int16_t  baseSpeed;
  int16_t  cornerSlow;
  uint8_t  command;                   // Command; consumed and cleared by control task
};

// Defined in the main .ino translation unit.
extern SharedState  g_shared;
extern portMUX_TYPE g_stateMux;

// Convenience wrappers so call sites read as intent, not as lock mechanics.
static inline void sharedLock()   { portENTER_CRITICAL(&g_stateMux); }
static inline void sharedUnlock() { portEXIT_CRITICAL(&g_stateMux); }
