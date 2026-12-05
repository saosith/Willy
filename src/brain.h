// brain: Willy's mood, worked out from what the phone tells it (D-003, D-012).
//
// Inputs come from the HTTP endpoints: Focus on/off and app open/close. Both take an
// optional name (?f=dnd, ?app=instagram) so switching straight from one app or Focus
// to another works even if iOS sends the "off/close" after the "on/open".
// update() turns that into a mood. No hardware here: plain logic, easy to test.
#pragma once
#include <stdint.h>

namespace brain {

enum class Mood : uint8_t {
  Sleep,     // Focus off
  Watch,     // Focus on, no trigger app open
  Annoyed,   // app open 0-10 s
  Angry,     // app open 10-20 s
  Furious,   // app open > 20 s
  Relieved,  // app just closed (3 s), then back to Watch
};

// name "" = unnamed. An unnamed off/close clears every name (safe reset).
void focusOn(const char* name, uint32_t now_ms);
void focusOff(const char* name, uint32_t now_ms);
void appOpen(const char* name, uint32_t now_ms);
void appClose(const char* name, uint32_t now_ms);

Mood update(uint32_t now_ms);   // call every loop; returns the current mood
Mood mood();
const char* moodName(Mood m);

bool focus();                          // any Focus on
uint8_t appCount();                    // trigger apps open
const char* appName(uint8_t i);
uint32_t upsetMs(uint32_t now_ms);     // how long Willy has been upset (0 if calm)

}  // namespace brain
