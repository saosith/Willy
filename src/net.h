// net: Wi-Fi connection and the HTTP endpoints the iPhone Shortcuts call.
//
//   GET /focus/on   /focus/off    optional ?f=<name>    (e.g. ?f=dnd, ?f=work)
//   GET /app/open   /app/close    optional ?app=<name>  (e.g. ?app=instagram)
//   GET /status                   JSON for testing (mood, focus, apps, uptime, Wi-Fi)
//
// Never blocks: begin() starts connecting, update() keeps things running.
#pragma once
#include <stdint.h>

namespace net {

void begin();
void update(uint32_t now_ms);
bool connected();

// Time (millis) the last phone request arrived, for latency measurement.
uint32_t lastEventMs();

}  // namespace net
