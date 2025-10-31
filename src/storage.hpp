#ifndef STORAGE_HPP
#define STORAGE_HPP

#include <Arduino.h>
#include <Preferences.h>
#include "config.h"

struct TrackParameters {
  float volume;
  float tone;
  float decay;
  uint8_t type;
};

struct StepData {
  bool active;
  bool accent;
  int8_t microTiming;
};

struct Pattern {
  StepData steps[NUM_TRACKS][MAX_STEPS];
  TrackParameters trackParams[NUM_TRACKS];
  uint8_t patternLength;
  uint16_t tempo;
  uint8_t swing;
};

class PatternStorage {
public:
  PatternStorage();
  void begin();
  bool savePattern(uint8_t slot, const Pattern &pattern);
  bool loadPattern(uint8_t slot, Pattern &pattern);
  bool hasPattern(uint8_t slot);

private:
  Preferences prefs;
  String keyForSlot(uint8_t slot);
};

#endif
