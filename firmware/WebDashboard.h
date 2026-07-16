/*
 * =============================================================================
 *  WebDashboard.h  -  Wi-Fi SoftAP + async WebSocket telemetry/tuning server.
 * -----------------------------------------------------------------------------
 *  Runs entirely on core 0. Brings up the access point, serves the single-page
 *  dashboard, and maintains the WebSocket: pushing telemetry out at ~20 Hz and
 *  parsing incoming tuning/command messages into g_shared. All access to shared
 *  state goes through the SharedState mutex, so the control loop on core 1 is
 *  never blocked for more than a few microseconds.
 * =============================================================================
 */
#pragma once
#include <Arduino.h>

namespace WebDashboard {

// Bring up Wi-Fi AP, HTTP routes, and the WebSocket. Call once from the
// network task before entering its loop.
void begin();

// Service the WebSocket: clean up dead clients and push a telemetry frame if
// the interval has elapsed. Call repeatedly from the network task loop.
void loop();

}  // namespace WebDashboard
