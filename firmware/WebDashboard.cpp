#include "WebDashboard.h"
#include "DashboardPage.h"
#include "Config.h"
#include "SharedState.h"

#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

namespace WebDashboard {

static AsyncWebServer s_server(80);
static AsyncWebSocket s_ws("/ws");
static uint32_t       s_lastPush = 0;

// Parse a single "key=value" message from the browser into shared state. Each
// write is a short critical section so the control loop is barely delayed.
static void handleMessage(const char* msg) {
  if (!strncmp(msg, "kp=", 3))     { float v = atof(msg + 3);  sharedLock(); g_shared.kp = v;        sharedUnlock(); }
  else if (!strncmp(msg, "kd=", 3)){ float v = atof(msg + 3);  sharedLock(); g_shared.kd = v;        sharedUnlock(); }
  else if (!strncmp(msg, "ki=", 3)){ float v = atof(msg + 3);  sharedLock(); g_shared.ki = v;        sharedUnlock(); }
  else if (!strncmp(msg, "base=", 5))   { int16_t v = (int16_t)atoi(msg + 5);  sharedLock(); g_shared.baseSpeed  = v; sharedUnlock(); }
  else if (!strncmp(msg, "corner=", 7)) { int16_t v = (int16_t)atoi(msg + 7);  sharedLock(); g_shared.cornerSlow = v; sharedUnlock(); }
  else if (!strncmp(msg, "cmd=", 4)) {
    const char* c = msg + 4;
    uint8_t code = CMD_NONE;
    if      (!strcmp(c, "run"))  code = CMD_RUN;
    else if (!strcmp(c, "stop")) code = CMD_STOP;
    else if (!strcmp(c, "cal"))  code = CMD_CALIBRATE;
    sharedLock(); g_shared.command = code; sharedUnlock();
  }
}

static void onWsEvent(AsyncWebSocket*, AsyncWebSocketClient*, AwsEventType type,
                      void* arg, uint8_t* data, size_t len) {
  if (type != WS_EVT_DATA) return;
  AwsFrameInfo* info = (AwsFrameInfo*)arg;
  if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
    char buf[64];
    size_t n = len < sizeof(buf) - 1 ? len : sizeof(buf) - 1;
    memcpy(buf, data, n);
    buf[n] = '\0';
    handleMessage(buf);
  }
}

void begin() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(cfg::AP_SSID, cfg::AP_PASS);
  WiFi.setSleep(false);                       // keep WebSocket latency low
  Serial.print("[WiFi] AP '"); Serial.print(cfg::AP_SSID);
  Serial.print("' -> http://"); Serial.println(WiFi.softAPIP());

  s_ws.onEvent(onWsEvent);
  s_server.addHandler(&s_ws);
  s_server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
    req->send(200, "text/html", DASHBOARD_HTML);
  });
  s_server.begin();
  s_lastPush = millis();
}

void loop() {
  s_ws.cleanupClients();

  if ((millis() - s_lastPush) < cfg::TELEMETRY_PERIOD_MS || s_ws.count() == 0) return;
  s_lastPush += cfg::TELEMETRY_PERIOD_MS;

  // Copy shared state out under the lock, then format the JSON outside it so the
  // critical section stays as short as possible.
  SharedState s;
  sharedLock();
  s = g_shared;
  sharedUnlock();

  char json[224];
  snprintf(json, sizeof(json),
    "{\"pos\":%d,\"p\":%d,\"d\":%d,\"corr\":%d,\"l\":%d,\"r\":%d,"
    "\"base\":%d,\"hz\":%lu,\"st\":%u,\"lv\":%u,\"cal\":%u,"
    "\"s\":[%u,%u,%u,%u,%u]}",
    s.linePosition, s.pTerm, s.dTerm, s.correction, s.leftCmd, s.rightCmd,
    s.activeBase, (unsigned long)s.loopHz, s.mode, s.lineVisible ? 1 : 0,
    s.calibrated ? 1 : 0,
    s.norm[0], s.norm[1], s.norm[2], s.norm[3], s.norm[4]);

  s_ws.textAll(json);
}

}  // namespace WebDashboard
