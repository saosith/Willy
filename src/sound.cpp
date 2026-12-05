#include "sound.h"

#include <Arduino.h>

#include "config.h"

namespace sound {
namespace {

const sounds::Sound* cur_ = nullptr;   // sound being played (nullptr = silent)
bool     loop_ = false;
uint8_t  step_ = 0;
uint32_t stepStart_ = 0;
uint16_t lastHz_ = 0;

brain::Mood mood_ = brain::Mood::Sleep;
uint32_t nextAt_ = 0;                  // when to play the mood's sound again
bool     repeating_ = false;

void output(uint16_t hz) {
  if (hz == lastHz_) return;
  if (hz == 0) {
    ledcWrite(PIN_BUZZER, 0);          // transistor off = silent
  } else {
    ledcChangeFrequency(PIN_BUZZER, hz, BUZZER_RES_BITS);
    ledcWrite(PIN_BUZZER, BUZZER_DUTY);
  }
  lastHz_ = hz;
}

// Advance the current table and set the pitch for this moment.
void advance(uint32_t now) {
  if (!cur_) return;
  const int32_t dt = (int32_t)(now - stepStart_);
  uint32_t t = dt > 0 ? dt : 0;                  // play() may have started a moment after `now`
  while (t >= cur_->steps[step_].ms) {           // step finished: move on
    t -= cur_->steps[step_].ms;
    stepStart_ += cur_->steps[step_].ms;
    if (++step_ >= cur_->count) {
      if (!loop_) { stop(); return; }
      step_ = 0;                                 // loop: start again with no gap
    }
  }
  const sounds::Step& s = cur_->steps[step_];
  const uint16_t hz = s.f0 == 0 ? 0 : s.f0 + (int32_t)(s.f1 - s.f0) * (int32_t)t / s.ms;
  output(hz);
}

// Play the repeating sound for an upset mood and schedule the next one.
void repeatFor(brain::Mood m, uint32_t now) {
  switch (m) {
    case brain::Mood::Annoyed: {
      const sounds::Sound& s = random(2) ? sounds::HMPH : sounds::HMPH2;
      play(s);
      nextAt_ = now + s.total_ms + ANNOYED_GAP_MS;
      repeating_ = true;
      break;
    }
    case brain::Mood::Angry:
      play(sounds::GRUMBLE);
      nextAt_ = now + sounds::GRUMBLE.total_ms + random(ANGRY_GAP_MIN_MS, ANGRY_GAP_MAX_MS + 1);
      repeating_ = true;
      break;
    case brain::Mood::Furious:
      play(sounds::SIREN, true);                 // nonstop, no gaps
      repeating_ = false;
      break;
    default:
      repeating_ = false;
  }
}

}  // namespace

void begin() {
  ledcAttach(PIN_BUZZER, 2000, BUZZER_RES_BITS);
  ledcWrite(PIN_BUZZER, 0);
  lastHz_ = 0;
  play(sounds::YAWN_CHIRP);
}

void play(const sounds::Sound& s, bool loop) {
  cur_ = &s;
  loop_ = loop;
  step_ = 0;
  stepStart_ = millis();
  lastHz_ = 0xFFFF;                    // force the first step to be written
  advance(stepStart_);
}

void stop() {
  cur_ = nullptr;
  loop_ = false;
  output(0);
}

bool busy() { return cur_ != nullptr; }

void tone(uint16_t hz) {
  cur_ = nullptr;
  output(hz);
}

void update(uint32_t now, brain::Mood mood) {
  if (mood != mood_) {                 // mood changed: sound for the new mood
    const brain::Mood old = mood_;
    mood_ = mood;
    repeating_ = false;
    stop();                            // ends a looping siren too
    if (mood == brain::Mood::Watch && old == brain::Mood::Sleep) play(sounds::ON_DUTY);
    else if (mood == brain::Mood::Relieved) play(sounds::YAY);
    else repeatFor(mood, now);
  } else if (repeating_ && (int32_t)(now - nextAt_) >= 0) {
    repeatFor(mood, now);
  }
  advance(now);
}

}  // namespace sound
