#include "audio.hpp"
#include <driver/dac.h>

static VoiceState voices[NUM_TRACKS];
static hw_timer_t *audioTimer = NULL;
static portMUX_TYPE audioMux = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR audioTimerISR() {
  portENTER_CRITICAL_ISR(&audioMux);
  
  float mixedSample = 0.0f;
  
  for (int i = 0; i < NUM_TRACKS; i++) {
    if (voices[i].active && voices[i].envelope > 0.001f) {
      float sample = 0.0f;
      
      if (voices[i].noiseLevel > 0.0f) {
        float noise = ((float)random(-1000, 1000) / 1000.0f) * voices[i].noiseLevel;
        sample += noise;
      }
      
      if (voices[i].toneMix > 0.0f) {
        float tone = sinf(voices[i].phase * 2.0f * PI) * voices[i].toneMix;
        sample += tone;
      }
      
      sample *= voices[i].envelope * voices[i].amplitude;
      mixedSample += sample;
      
      voices[i].phase += voices[i].phaseIncrement;
      if (voices[i].phase >= 1.0f) voices[i].phase -= 1.0f;
      
      voices[i].envelope *= voices[i].envelopeDecay;
      
      voices[i].frequency *= voices[i].pitchDecay;
      if (voices[i].frequency < voices[i].minFrequency) {
        voices[i].frequency = voices[i].minFrequency;
      }
      voices[i].phaseIncrement = voices[i].frequency / (float)SAMPLE_RATE;
      
      if (voices[i].envelope < 0.001f) {
        voices[i].active = false;
      }
    }
  }
  
  mixedSample = constrain(mixedSample, -1.0f, 1.0f);
  uint8_t dacValue = (uint8_t)((mixedSample + 1.0f) * 127.5f);
  dac_output_voltage(DAC_CHANNEL_1, dacValue);
  
  portEXIT_CRITICAL_ISR(&audioMux);
}

void audioInit() {
  dac_output_enable(DAC_CHANNEL_1);
  
  for (int i = 0; i < NUM_TRACKS; i++) {
    voices[i].active = false;
    voices[i].phase = 0.0f;
    voices[i].envelope = 0.0f;
  }
  
  audioTimer = timerBegin(0, 80, true);
  timerAttachInterrupt(audioTimer, &audioTimerISR, true);
  timerAlarmWrite(audioTimer, 1000000 / SAMPLE_RATE, true);
  timerAlarmEnable(audioTimer);
}

void audioUpdate() {
}

void audioTrigger(uint8_t track, bool accent, const float tone, const float decay, const float volume, uint8_t type) {
  if (track >= NUM_TRACKS) return;
  
  portENTER_CRITICAL(&audioMux);
  
  VoiceState &v = voices[track];
  float toneAmount = constrain(tone, 0.0f, 1.0f);
  float decayAmount = constrain(decay, 0.0f, 1.0f);
  float volumeAmount = constrain(volume, 0.0f, 1.0f);
  uint8_t variant = type % 4;
  
  v.active = true;
  v.phase = 0.0f;
  v.envelope = 1.0f;
  v.amplitude = volumeAmount * (accent ? 1.5f : 1.0f);
  v.pitchDecay = 1.0f;
  v.minFrequency = 0.0f;
  
  switch (track) {
    case TRACK_KICK: {
      const float baseFreq[] = {160.0f, 130.0f, 90.0f, 200.0f};
      const float freqRange[] = {120.0f, 100.0f, 80.0f, 150.0f};
      const float noiseLevels[] = {0.08f, 0.12f, 0.05f, 0.07f};
      const float baseDecay[] = {0.996f, 0.994f, 0.993f, 0.997f};
      const float decayScale[] = {0.004f, 0.005f, 0.006f, 0.003f};
      const float minFreq[] = {45.0f, 38.0f, 32.0f, 55.0f};
      const float dropRate[] = {0.9994f, 0.9988f, 0.9982f, 0.9996f};
      v.frequency = baseFreq[variant] + toneAmount * freqRange[variant];
      v.phaseIncrement = v.frequency / (float)SAMPLE_RATE;
      v.toneMix = 1.0f;
      v.noiseLevel = noiseLevels[variant];
      v.envelopeDecay = baseDecay[variant] - (decayAmount * decayScale[variant]);
      if (v.envelopeDecay < 0.90f) v.envelopeDecay = 0.90f;
      v.pitchDecay = dropRate[variant];
      v.minFrequency = minFreq[variant];
      break;
    }
      
    case TRACK_SNARE: {
      const float baseFreq[] = {220.0f, 240.0f, 280.0f, 200.0f};
      const float toneMixLevels[] = {0.30f, 0.35f, 0.40f, 0.25f};
      const float noiseLevels[] = {0.70f, 0.78f, 0.82f, 0.65f};
      const float baseDecay[] = {0.980f, 0.975f, 0.970f, 0.985f};
      const float decayScale[] = {0.012f, 0.014f, 0.016f, 0.010f};
      v.frequency = baseFreq[variant] + toneAmount * 90.0f;
      v.phaseIncrement = v.frequency / (float)SAMPLE_RATE;
      v.toneMix = toneMixLevels[variant];
      v.noiseLevel = noiseLevels[variant];
      v.envelopeDecay = baseDecay[variant] - (decayAmount * decayScale[variant]);
      if (v.envelopeDecay < 0.85f) v.envelopeDecay = 0.85f;
      v.pitchDecay = 1.0f;
      v.minFrequency = v.frequency;
      break;
    }
      
    case TRACK_HAT: {
      const float baseFreq[] = {9000.0f, 11000.0f, 7000.0f, 10000.0f};
      const float noiseLevels[] = {0.60f, 0.70f, 0.55f, 0.65f};
      const float toneMixLevels[] = {0.05f, 0.10f, 0.20f, 0.08f};
      const float baseDecay[] = {0.930f, 0.920f, 0.915f, 0.940f};
      const float decayScale[] = {0.050f, 0.055f, 0.060f, 0.045f};
      v.frequency = baseFreq[variant] + toneAmount * 2000.0f;
      v.phaseIncrement = v.frequency / (float)SAMPLE_RATE;
      v.toneMix = toneMixLevels[variant];
      v.noiseLevel = noiseLevels[variant];
      v.envelopeDecay = baseDecay[variant] - (decayAmount * decayScale[variant]);
      if (v.envelopeDecay < 0.80f) v.envelopeDecay = 0.80f;
      v.pitchDecay = 1.0f;
      v.minFrequency = v.frequency;
      break;
    }
      
    case TRACK_PERC: {
      const float baseFreq[] = {350.0f, 420.0f, 520.0f, 280.0f};
      const float freqRange[] = {500.0f, 300.0f, 420.0f, 650.0f};
      const float noiseLevels[] = {0.05f, 0.20f, 0.10f, 0.0f};
      const float baseDecay[] = {0.965f, 0.958f, 0.962f, 0.970f};
      const float decayScale[] = {0.020f, 0.025f, 0.018f, 0.015f};
      const float dropRate[] = {1.0f, 0.9992f, 0.9995f, 1.0f};
      const float minFreq[] = {baseFreq[0], baseFreq[1], 180.0f, baseFreq[3]};
      v.frequency = baseFreq[variant] + toneAmount * freqRange[variant];
      v.phaseIncrement = v.frequency / (float)SAMPLE_RATE;
      v.toneMix = 1.0f;
      v.noiseLevel = noiseLevels[variant];
      v.envelopeDecay = baseDecay[variant] - (decayAmount * decayScale[variant]);
      if (v.envelopeDecay < 0.88f) v.envelopeDecay = 0.88f;
      v.pitchDecay = dropRate[variant];
      v.minFrequency = minFreq[variant];
      break;
    }
  }
  
  portEXIT_CRITICAL(&audioMux);
}
