#ifndef AUDIO_HPP
#define AUDIO_HPP

#include <Arduino.h>
#include "config.h"

struct VoiceState {
  bool active;
  float phase;
  float frequency;
  float amplitude;
  float envelope;
  float envelopeDecay;
  float noiseLevel;
  float toneMix;
  float phaseIncrement;
  float pitchDecay;
  float minFrequency;
};

void audioInit();
void audioUpdate();
void audioTrigger(uint8_t track, bool accent, const float tone, const float decay, const float volume, uint8_t type);

#endif
