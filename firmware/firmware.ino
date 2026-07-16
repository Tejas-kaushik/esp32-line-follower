/*
 * =============================================================================
 *  ESP32 Autonomous Line-Following Robot
 *  Dual-core FreeRTOS firmware with a live Wi-Fi tuning dashboard.
 * -----------------------------------------------------------------------------
 *  Board : DOIT ESP32 DEVKIT V1  (ESP32-D0WD-V3)
 *  Core  : Arduino-ESP32 v3.x    (REQUIRED)
 *  Libs  : ESP32Async/AsyncTCP + ESP32Async/ESPAsyncWebServer
 *
 *  This .ino is deliberately thin: it owns only the shared state, the operating
 *  state machine, the physical button, and the two-core task split. Everything
 *  else lives in a dedicated module:
 *      Config.h        - all pins and tunables
 *      SharedState.h   - the inter-core data contract + mutex
 *      Motors.*        - L298N differential drive
 *      Sensors.*       - IR array, calibration, line fusion
 *      Controller.*    - PD control, corner slowdown, recovery
 *      WebDashboard.*  - Wi-Fi AP + WebSocket telemetry/tuning
 *
 *  CORE SPLIT (the reason this is v2 and not a super-loop):
 *      core 1 : controlTask - 200 Hz hard-real-time periodic task, top priority
 *      core 0 : networkTask - Wi-Fi radio + WebSocket + telemetry
 *  They share only g_shared, guarded by g_stateMux. The control loop's measured
 *  frequency holds steady under network load - that isolation is the point.
 *
 *  POWER / SAFETY: the L298N generates 5 V (its 5V-EN jumper is fitted) and
 *  feeds the ESP32 via VIN. NEVER connect USB while the battery is on.
 *      upload -> battery OFF, USB in.     run -> USB out, battery ON.
 * =============================================================================
 */

#include <Arduino.h>
#include "Config.h"
#include "SharedState.h"
#include "Motors.h"
#include "Sensors.h"
#include "Controller.h"
#include "WebDashboard.h"

#if !defined(ESP_ARDUINO_VERSION_MAJOR) || (ESP_ARDUINO_VERSION_MAJOR < 3)
  #error "Arduino-ESP32 core v3.x required. Boards Manager > esp32 > update to 3.x"
#endif

// ---- Definitions of the objects declared 'extern' in SharedState.h ----------
SharedState  g_shared;
portMUX_TYPE g_stateMux = portMUX_INITIALIZER_UNLOCKED;

// ---- Control-task-private state ---------------------------------------------
static RobotMode s_mode        = MODE_IDLE;
static uint32_t  s_modeStartMs = 0;

static bool      s_btnDown   = false;
static uint32_t  s_btnDownMs = 0, s_btnEdgeMs = 0;
static bool      s_ledOn     = false;
static uint32_t  s_ledMs     = 0;

// ---- Forward declarations ---------------------------------------------------
static void controlTask(void* pv);
static void networkTask(void* pv);
static void enterMode(RobotMode next, uint32_t nowMs);
static void updateMode(uint32_t nowMs);
static void updateButton(uint32_t nowMs);
static void updateLed(uint32_t nowMs);
static void syncFromShared(uint32_t nowMs);
static void publishToShared(void);

/* ============================================================ setup() ====== */
void setup() {
  Serial.begin(cfg::SERIAL_BAUD);
  delay(200);

  pinMode(cfg::PIN_STATUS_LED, OUTPUT);
  digitalWrite(cfg::PIN_STATUS_LED, LOW);
  pinMode(cfg::PIN_BUTTON, INPUT_PULLUP);

  Serial.println("\n=== ESP32 Line Follower | dual-core + Wi-Fi dashboard ===");

  Motors::begin();
  Controller::begin();
  const bool cal = Sensors::begin();
  Serial.println(cal ? "[CAL ] Calibration loaded from flash."
                     : "[CAL ] Not calibrated - hold BOOT or use the dashboard.");

  // Seed shared state with defaults so the dashboard sliders match the firmware.
  g_shared.kp = cfg::DEFAULT_KP; g_shared.kd = cfg::DEFAULT_KD; g_shared.ki = cfg::DEFAULT_KI;
  g_shared.baseSpeed = cfg::DEFAULT_BASE_SPEED; g_shared.cornerSlow = cfg::DEFAULT_CORNER_SLOW;
  g_shared.command = CMD_NONE; g_shared.calibrated = cal; g_shared.mode = MODE_IDLE;

  // core 1: protected real-time control task (priority 3).
  xTaskCreatePinnedToCore(controlTask, "control", 4096, nullptr, 3, nullptr, 1);
  // core 0: Wi-Fi + web server (priority 1).
  xTaskCreatePinnedToCore(networkTask, "network", 8192, nullptr, 1, nullptr, 0);

  Serial.println("[BOOT] Tasks running. Join Wi-Fi and open http://192.168.4.1");
}

// loopTask also lives on core 1; keep it asleep so it never competes with the
// control task. All real work happens in the two tasks above.
void loop() { vTaskDelay(pdMS_TO_TICKS(1000)); }

/* ================================================== CORE 1: CONTROL ========
 * A strict fixed-rate periodic task. vTaskDelayUntil sleeps until the next
 * period boundary, so the loop runs at an exact cadence and frees the CPU in
 * between rather than busy-waiting.
 * =========================================================================== */
static void controlTask(void* pv) {
  const uint32_t now0 = millis();
  s_modeStartMs = now0; s_ledMs = now0;
  enterMode(MODE_IDLE, now0);

  uint32_t loops = 0, lastHzMs = now0;
  TickType_t lastWake = xTaskGetTickCount();

  for (;;) {
    const uint32_t nowMs = millis();

    syncFromShared(nowMs);       // pull slider/button commands
    updateButton(nowMs);         // physical BOOT button
    Sensors::read();
    updateMode(nowMs);           // runs the controller when in RUN

    // Measured control frequency: should read a rock-solid ~200 Hz even while
    // the browser hammers the WebSocket. That stability is the proof that the
    // dual-core split isolates control from networking.
    loops++;
    if ((nowMs - lastHzMs) >= 1000) {
      sharedLock(); g_shared.loopHz = loops; sharedUnlock();
      loops = 0; lastHzMs += 1000;
    }

    updateLed(nowMs);
    publishToShared();

    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(cfg::CONTROL_PERIOD_MS));
  }
}

/* ================================================== CORE 0: NETWORK ======== */
static void networkTask(void* pv) {
  WebDashboard::begin();
  for (;;) {
    WebDashboard::loop();
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

/* ============================================= shared-state marshalling ===== */
static void syncFromShared(uint32_t nowMs) {
  float kp, kd, ki; int16_t base, corner; uint8_t cmd;

  sharedLock();
  kp = g_shared.kp; kd = g_shared.kd; ki = g_shared.ki;
  base = g_shared.baseSpeed; corner = g_shared.cornerSlow;
  cmd = g_shared.command; g_shared.command = CMD_NONE;
  sharedUnlock();

  Controller::setGains(kp, kd, ki, base, corner);

  switch (cmd) {
    case CMD_RUN:       if (s_mode == MODE_IDLE && Sensors::isCalibrated()) enterMode(MODE_ARM, nowMs); break;
    case CMD_STOP:      if (s_mode != MODE_IDLE) enterMode(MODE_IDLE, nowMs); break;
    case CMD_CALIBRATE: enterMode(MODE_CALIBRATE, nowMs); break;
    default: break;
  }
}

static void publishToShared(void) {
  sharedLock();
  for (uint8_t i = 0; i < cfg::SENSOR_COUNT; i++) g_shared.norm[i] = Sensors::normalised(i);
  g_shared.linePosition = Sensors::position();
  g_shared.pTerm = Controller::pTerm();   g_shared.dTerm = Controller::dTerm();
  g_shared.correction = Controller::correction();
  g_shared.leftCmd = Controller::leftCmd(); g_shared.rightCmd = Controller::rightCmd();
  g_shared.activeBase = Controller::activeBase();
  g_shared.lineVisible = Sensors::lineVisible();
  g_shared.calibrated  = Sensors::isCalibrated();
  g_shared.mode = s_mode;
  sharedUnlock();
}

/* ================================================== state machine =========== */
static void enterMode(RobotMode next, uint32_t nowMs) {
  s_mode = next; s_modeStartMs = nowMs;
  switch (next) {
    case MODE_IDLE:      Motors::stop(); Controller::reset();
                         Serial.println("[MODE] IDLE"); break;
    case MODE_CALIBRATE: Motors::stop(); Sensors::calibrationBegin();
                         Serial.println("[MODE] CALIBRATE - sweep across the line for 12 s"); break;
    case MODE_ARM:       Motors::stop();
                         Serial.println("[MODE] ARM - 3 s"); break;
    case MODE_RUN:       Controller::reset();
                         Serial.println("[MODE] RUN"); break;
  }
}

static void updateMode(uint32_t nowMs) {
  const uint32_t elapsed = nowMs - s_modeStartMs;
  switch (s_mode) {
    case MODE_IDLE:
      if (Sensors::isCalibrated()) Sensors::computePosition();   // keep telemetry live
      break;
    case MODE_CALIBRATE:
      Sensors::calibrationSample();
      if (elapsed >= cfg::CALIBRATE_DURATION_MS) { Sensors::calibrationFinish(); enterMode(MODE_IDLE, nowMs); }
      break;
    case MODE_ARM:
      if (elapsed >= cfg::ARM_DURATION_MS) enterMode(MODE_RUN, nowMs);
      break;
    case MODE_RUN:
      if (!Controller::update(nowMs)) { Serial.println("[STOP] line lost"); enterMode(MODE_IDLE, nowMs); }
      break;
  }
}

/* ================================================== BOOT button ============= */
// Active-low with the on-board pull-up. Tap toggles RUN/IDLE; a long press
// starts calibration. Edges within DEBOUNCE_MS of each other are ignored.
static void updateButton(uint32_t nowMs) {
  const bool down = (digitalRead(cfg::PIN_BUTTON) == LOW);
  if (down == s_btnDown) return;
  if ((nowMs - s_btnEdgeMs) < cfg::DEBOUNCE_MS) return;
  s_btnEdgeMs = nowMs; s_btnDown = down;

  if (down) { s_btnDownMs = nowMs; return; }

  const uint32_t held = nowMs - s_btnDownMs;
  if (held >= cfg::LONG_PRESS_MS) { enterMode(MODE_CALIBRATE, nowMs); return; }
  if (s_mode == MODE_RUN || s_mode == MODE_ARM) enterMode(MODE_IDLE, nowMs);
  else if (s_mode == MODE_IDLE && Sensors::isCalibrated()) enterMode(MODE_ARM, nowMs);
}

/* ================================================== status LED ============== */
// IDLE = slow blink, CALIBRATE/ARM = fast blink, RUN = solid on.
static void updateLed(uint32_t nowMs) {
  if (s_mode == MODE_RUN) { digitalWrite(cfg::PIN_STATUS_LED, HIGH); s_ledOn = true; return; }
  const uint32_t period = (s_mode == MODE_IDLE) ? 500 : 100;
  if ((nowMs - s_ledMs) < period) return;
  s_ledMs = nowMs; s_ledOn = !s_ledOn;
  digitalWrite(cfg::PIN_STATUS_LED, s_ledOn ? HIGH : LOW);
}
