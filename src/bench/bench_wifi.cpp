// bench_wifi: test Wi-Fi, the HTTP endpoints and the mood logic on a bare ESP32-C3.
// No other parts needed. Build + upload + monitor:
//   pio run -e bench_wifi -t upload -t monitor
//
// Then from the laptop (same Wi-Fi), using the IP printed on the serial monitor:
//   curl http://<ip>/focus/on
//   curl http://<ip>/app/open?app=instagram      (mood: ANNOYED, ANGRY at 10 s, FURIOUS at 20 s)
//   curl http://<ip>/app/close?app=instagram     (RELIEVED for 3 s, then WATCH)
//   curl http://<ip>/status
// Then point the iPhone Shortcuts automations at the same URLs.
#include <Arduino.h>

#include "brain.h"
#include "net.h"

static brain::Mood lastMood = brain::Mood::Sleep;

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}   // give the USB serial monitor time to attach
  Serial.println("\n=== Willy bench_wifi ===");
  net::begin();
}

void loop() {
  const uint32_t now = millis();
  net::update(now);
  const brain::Mood m = brain::update(now);
  if (m != lastMood) {      // also catches changes made by time (10 s, 20 s, 3 s)
    Serial.printf("[%lu ms] mood %s -> %s (%lu ms after last phone request)\n",
                  (unsigned long)now, brain::moodName(lastMood), brain::moodName(m),
                  (unsigned long)(now - net::lastEventMs()));
    lastMood = m;
  }
  delay(10);   // bench only; the real program paces itself without delay()
}
