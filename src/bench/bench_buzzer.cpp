// bench_buzzer: test the buzzer (GPIO3 -> 2N3904 -> 12085) on its own. No Wi-Fi needed.
//   pio run -e bench_buzzer -t upload -t monitor
//
// 1. Resonance sweep: plays 500 Hz to 5000 Hz in 250 Hz steps (0.4 s each) and prints
//    each frequency. Note the loudest one: that is the buzzer's natural frequency.
// 2. Plays every sound table once, with its name, 1 s apart.
// 3. Walks through the moods with the real sound logic (same as the robot):
//    SLEEP -> WATCH -> ANNOYED 10 s -> ANGRY 10 s -> FURIOUS 5 s -> RELIEVED -> WATCH.
// Then repeats. Type any key in the serial monitor to skip ahead.
#include <Arduino.h>

#include "brain.h"
#include "sound.h"

static bool skip() {
  if (!Serial.available()) return false;
  while (Serial.available()) Serial.read();
  return true;
}

// Run the sound engine for `ms` (or until a key is pressed), like loop() would.
static void runFor(uint32_t ms, brain::Mood mood) {
  const uint32_t start = millis();
  while (millis() - start < ms && !skip()) {
    sound::update(millis(), mood);
    delay(5);
  }
}

static void playAndWait(const char* name, const sounds::Sound& s) {
  Serial.printf("  %-10s %u ms\n", name, s.total_ms);
  sound::play(s);
  while (sound::busy()) runFor(5, brain::Mood::Sleep);
  delay(1000);
}

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}
  Serial.println("\n=== Willy bench_buzzer ===");
  sound::begin();                                   // plays the wake-up yawn
  runFor(1500, brain::Mood::Sleep);
}

void loop() {
  Serial.println("\n1) Resonance sweep (listen for the loudest):");
  for (uint16_t hz = 500; hz <= 5000; hz += 250) {
    Serial.printf("  %u Hz\n", hz);
    sound::tone(hz);
    const uint32_t t = millis();
    while (millis() - t < 400) if (skip()) break;
  }
  sound::tone(0);
  delay(1000);

  Serial.println("\n2) Every sound:");
  playAndWait("YAWN_CHIRP", sounds::YAWN_CHIRP);
  playAndWait("ON_DUTY", sounds::ON_DUTY);
  playAndWait("HMPH", sounds::HMPH);
  playAndWait("HMPH2", sounds::HMPH2);
  playAndWait("GRUMBLE", sounds::GRUMBLE);
  playAndWait("SIREN", sounds::SIREN);
  playAndWait("YAY", sounds::YAY);
  playAndWait("YELP", sounds::YELP);
  playAndWait("HUH", sounds::HUH);
  playAndWait("WAH", sounds::WAH);

  Serial.println("\n3) Moods with the real sound logic:");
  struct { brain::Mood m; uint32_t ms; } walk[] = {
    {brain::Mood::Sleep, 1000},   {brain::Mood::Watch, 2000},  {brain::Mood::Annoyed, 10000},
    {brain::Mood::Angry, 10000},  {brain::Mood::Furious, 5000}, {brain::Mood::Relieved, 3000},
    {brain::Mood::Watch, 2000},
  };
  for (auto& w : walk) {
    Serial.printf("  %s\n", brain::moodName(w.m));
    runFor(w.ms, w.m);
  }
  sound::update(millis(), brain::Mood::Sleep);
  delay(2000);
}
