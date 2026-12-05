#include "net.h"

#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>

#include "brain.h"
#include "config.h"
#include "secrets.h"

namespace net {
namespace {

WebServer server(HTTP_PORT);
bool     wasConnected_ = false;
bool     serverStarted_ = false;
uint32_t lastTryMs_ = 0;
uint32_t lastEventMs_ = 0;

// Saved networks, tried in this order (D-014): home Wi-Fi first, iPhone hotspot as backup.
struct Network {
  const char* ssid;
  const char* password;
  bool fixedIp;   // true = use HOTSPOT_IP, false = the router hands out the address
};
const Network NETWORKS[] = {
  {HOME_SSID, HOME_PASSWORD, false},
  {HOTSPOT_SSID, HOTSPOT_PASSWORD, true},
};
constexpr int8_t NUM_NETWORKS = sizeof(NETWORKS) / sizeof(NETWORKS[0]);
int8_t current_ = -1;

// Move on to the next saved network (skips empty ones) and start connecting.
void startNextWifi() {
  for (int8_t k = 0; k < NUM_NETWORKS; k++) {
    current_ = (current_ + 1) % NUM_NETWORKS;
    const Network& n = NETWORKS[current_];
    if (n.ssid[0] == '\0') continue;
    WiFi.disconnect();
    if (n.fixedIp) {
      const IPAddress gw(HOTSPOT_GW);
      WiFi.config(IPAddress(HOTSPOT_IP), gw, IPAddress(HOTSPOT_MASK), gw);
    } else {
      WiFi.config(IPAddress(), IPAddress(), IPAddress());   // automatic address
    }
    WiFi.begin(n.ssid, n.password);
    if (WIFI_LOW_TX_POWER) WiFi.setTxPower(WIFI_POWER_8_5dBm);   // must come after begin()
    Serial.printf("Wi-Fi: trying %s ...\n", n.ssid);
    return;
  }
  Serial.println("Wi-Fi: no networks saved in secrets.h");
}

// Handle one phone event: update the brain, log it, answer the phone.
void event(const char* path, const String& name, void (*fn)(const char*, uint32_t)) {
  const uint32_t now = millis();
  lastEventMs_ = now;
  fn(name.c_str(), now);
  const brain::Mood m = brain::update(now);
  Serial.printf("[%lu ms] %s%s%s -> %s\n", (unsigned long)now, path,
                name.length() ? " " : "", name.c_str(), brain::moodName(m));
  server.send(200, "text/plain", String("ok ") + brain::moodName(m) + "\n");
}

void handleStatus() {
  const uint32_t now = millis();
  String apps = "[";
  for (uint8_t i = 0; i < brain::appCount(); i++) {
    if (i) apps += ",";
    apps += "\"" + String(brain::appName(i)) + "\"";
  }
  apps += "]";
  String json = "{";
  json += "\"mood\":\"" + String(brain::moodName(brain::update(now))) + "\",";
  json += "\"focus\":" + String(brain::focus() ? "true" : "false") + ",";
  json += "\"apps\":" + apps + ",";
  json += "\"upset_ms\":" + String(brain::upsetMs(now)) + ",";
  json += "\"uptime_ms\":" + String(now) + ",";
  json += "\"last_event_ms\":" + String(lastEventMs_) + ",";
  json += "\"wifi\":\"" + WiFi.SSID() + "\",";
  json += "\"rssi_dbm\":" + String(WiFi.RSSI());
  json += "}\n";
  server.send(200, "application/json", json);
}

void setupRoutes() {
  server.on("/focus/on",  [] { event("/focus/on",  server.arg("f"),   brain::focusOn); });
  server.on("/focus/off", [] { event("/focus/off", server.arg("f"),   brain::focusOff); });
  server.on("/app/open",  [] { event("/app/open",  server.arg("app"), brain::appOpen); });
  server.on("/app/close", [] { event("/app/close", server.arg("app"), brain::appClose); });
  server.on("/status", handleStatus);
  server.onNotFound([] {
    server.send(404, "text/plain",
                "Willy endpoints: /focus/on /focus/off /app/open /app/close /status\n");
  });
}

}  // namespace

void begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  setupRoutes();
  startNextWifi();
  lastTryMs_ = millis();
}

void update(uint32_t now) {
  const bool isConnected = WiFi.status() == WL_CONNECTED;

  if (isConnected && !wasConnected_) {
    Serial.printf("Wi-Fi: connected to %s. IP %s  MAC %s  signal %d dBm\n",
                  WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(),
                  WiFi.macAddress().c_str(), WiFi.RSSI());
    if (!serverStarted_) {
      server.begin();
      serverStarted_ = true;
    }
    if (MDNS.begin(HOSTNAME)) {
      MDNS.addService("http", "tcp", HTTP_PORT);
      Serial.printf("Also reachable at http://%s.local\n", HOSTNAME);
    }
  } else if (!isConnected && wasConnected_) {
    Serial.println("Wi-Fi: lost connection, retrying");
    MDNS.end();
    lastTryMs_ = now;
  }
  wasConnected_ = isConnected;

  if (!isConnected && now - lastTryMs_ >= WIFI_TRY_MS) {   // no luck: try the next network
    startNextWifi();
    lastTryMs_ = now;
  }

  if (serverStarted_) server.handleClient();
}

bool connected() { return WiFi.status() == WL_CONNECTED; }
uint32_t lastEventMs() { return lastEventMs_; }

}  // namespace net
