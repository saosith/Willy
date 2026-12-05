// Willy: the full robot program.
// Each module has begin() and update(now). loop() never waits, so Wi-Fi, face,
// sound and motors all keep running together. Priority each pass (FIRMWARE_PLAN.md):
//   1. battery low  2. edge seen  3. mood from the phone
// Modules still to come: face, motion, edge, battery (one bench test each first).
#include <Arduino.h>

#include "brain.h"
#include "config.h"
#include "net.h"
#include "sound.h"

constexpr uint32_t LOOP_MS = 10;

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 1500) {}
  Serial.println("\n=== Willy ===");
  sound::begin();   // wake-up yawn
  net::begin();
}

void loop() {
  static uint32_t lastLoop = 0;
  const uint32_t now = millis();
  if (now - lastLoop < LOOP_MS) return;
  lastLoop = now;

  net::update(now);
  const brain::Mood mood = brain::update(now);
  sound::update(now, mood);
  // face / motion will use `mood` too
}
