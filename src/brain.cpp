#include "brain.h"

#include <ctype.h>
#include <string.h>

#include "config.h"

namespace brain {
namespace {

// A small set of names ("instagram", "dnd", ...). Unnamed events use "*".
struct NameSet {
  static constexpr uint8_t MAX = 8, LEN = 16;
  char names[MAX][LEN + 1] = {};
  uint8_t count = 0;

  static void clean(const char* in, char* out) {   // lower-case, cut to LEN, "" -> "*"
    uint8_t n = 0;
    for (; in && in[n] && n < LEN; n++) out[n] = (char)tolower((unsigned char)in[n]);
    out[n] = '\0';
    if (n == 0) strcpy(out, "*");
  }
  int find(const char* key) const {
    for (uint8_t i = 0; i < count; i++)
      if (strcmp(names[i], key) == 0) return i;
    return -1;
  }
  void add(const char* name) {
    char key[LEN + 1];
    clean(name, key);
    if (find(key) >= 0 || count >= MAX) return;
    strcpy(names[count++], key);
  }
  void remove(const char* name) {
    char key[LEN + 1];
    clean(name, key);
    if (strcmp(key, "*") == 0) { count = 0; return; }   // unnamed close = clear all
    int i = find(key);
    if (i < 0) return;
    strcpy(names[i], names[--count]);                    // move the last one into the gap
  }
};

NameSet focuses, apps;
Mood     mood_ = Mood::Sleep;
bool     upset_ = false;          // currently annoyed/angry/furious
uint32_t upsetSince_ = 0;
uint32_t lastCloseMs_ = 0;
uint32_t relievedUntil_ = 0;
bool     relieved_ = false;
bool     hasMemory_ = false;      // D-015: remember how upset Willy was
uint32_t memoryUpsetMs_ = 0;      //   how long he had been upset when the app closed
uint32_t memoryAtMs_ = 0;         //   when that was

// true if `a` is at or after `b` (safe when millis() wraps after ~49 days)
bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

}  // namespace

void focusOn(const char* name, uint32_t)  { focuses.add(name); }
void focusOff(const char* name, uint32_t) { focuses.remove(name); }
void appOpen(const char* name, uint32_t)  { apps.add(name); }
void appClose(const char* name, uint32_t now_ms) {
  apps.remove(name);
  lastCloseMs_ = now_ms;
}

Mood update(uint32_t now) {
  const bool focusOn = focuses.count > 0;
  const bool appOn = apps.count > 0;

  if (!focusOn) {                       // Focus off: sleep, forget any upset state
    upset_ = relieved_ = hasMemory_ = false;
    return mood_ = Mood::Sleep;
  }

  if (appOn) {                          // upset: mood grows with time
    if (!upset_) {
      upset_ = true;
      const bool remember = hasMemory_ && !reached(now, memoryAtMs_ + REOPEN_MEMORY_MS);
      upsetSince_ = remember ? now - memoryUpsetMs_ : now;   // resume, or start over
      hasMemory_ = false;
    }
    relieved_ = false;
    const uint32_t t = now - upsetSince_;
    if (t >= ANGRY_TO_FURIOUS_MS)       mood_ = Mood::Furious;
    else if (t >= ANNOYED_TO_ANGRY_MS)  mood_ = Mood::Angry;
    else                                mood_ = Mood::Annoyed;
    return mood_;
  }

  if (upset_) {                         // app just closed
    if (!reached(now, lastCloseMs_ + APP_CLOSE_GRACE_MS))
      return mood_;                     // grace: maybe switching apps, stay upset
    upset_ = false;
    hasMemory_ = true;
    memoryUpsetMs_ = lastCloseMs_ - upsetSince_;
    memoryAtMs_ = lastCloseMs_;
    relieved_ = true;
    relievedUntil_ = now + RELIEVED_MS;
  }

  if (relieved_ && !reached(now, relievedUntil_)) return mood_ = Mood::Relieved;
  relieved_ = false;
  return mood_ = Mood::Watch;
}

Mood mood() { return mood_; }

const char* moodName(Mood m) {
  switch (m) {
    case Mood::Sleep:    return "SLEEP";
    case Mood::Watch:    return "WATCH";
    case Mood::Annoyed:  return "ANNOYED";
    case Mood::Angry:    return "ANGRY";
    case Mood::Furious:  return "FURIOUS";
    case Mood::Relieved: return "RELIEVED";
  }
  return "?";
}

bool focus() { return focuses.count > 0; }
uint8_t appCount() { return apps.count; }
const char* appName(uint8_t i) { return i < apps.count ? apps.names[i] : ""; }
uint32_t upsetMs(uint32_t now) { return upset_ ? now - upsetSince_ : 0; }

}  // namespace brain
