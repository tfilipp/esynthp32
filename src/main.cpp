#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP32Encoder.h>
#include <esp_system.h>
#include "config.h"
#include "storage.hpp"
#include "audio.hpp"

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
ESP32Encoder encoder;
PatternStorage storage;

Pattern currentPattern;
Pattern patternClipboard;
bool hasPatternClipboard = false;

StepData trackClipboard[MAX_STEPS];
uint8_t trackClipboardLength = MAX_STEPS;
bool hasTrackClipboard = false;

UIMode currentMode = MODE_STEPS;
uint8_t currentTrack = TRACK_KICK;
uint8_t currentStep = 0;
uint8_t currentPatternSlot = 0;

TrackState trackStates[NUM_TRACKS] = {STATE_NORMAL, STATE_NORMAL, STATE_NORMAL, STATE_NORMAL};

bool isPlaying = false;
bool isRecording = false;
uint8_t playbackStep = 0;
unsigned long lastStepTime = 0;
float stepIntervalMs = 0.0f;

int32_t lastEncoderValue = 0;

bool btn1State = HIGH, btn2State = HIGH, btn3State = HIGH;
bool btn1Last = HIGH, btn2Last = HIGH, btn3Last = HIGH;
unsigned long btn1PressTime = 0, btn2PressTime = 0, btn3PressTime = 0;
bool btn1Long = false, btn2Long = false, btn3Long = false;

unsigned long lastLedToggle = 0;
bool ledState = false;

unsigned long tapTimes[4] = {0, 0, 0, 0};
uint8_t tapCount = 0;

String statusMessage = "";
unsigned long statusMessageTime = 0;

const char* trackNames[] = {"KICK", "SNRE", "HAT", "PERC"};
const char* trackParamNames[] = {"VOL", "TONE", "DEC", "TYPE"};
const char* trackParamFullNames[] = {"Volume", "Tone", "Decay", "Type"};
const char* tempoParamNames[] = {"Tempo", "Swing"};

uint8_t currentTrackParam = 0;
uint8_t tempoParamIndex = 0;

bool pendingPlayStart = false;
unsigned long pendingPlayTime = 0;

void initPattern() {
  currentPattern.patternLength = 16;
  currentPattern.tempo = DEFAULT_BPM;
  currentPattern.swing = 0;
  
  for (int t = 0; t < NUM_TRACKS; t++) {
    currentPattern.trackParams[t].volume = 0.7f;
    currentPattern.trackParams[t].tone = 0.5f;
    currentPattern.trackParams[t].decay = 0.5f;
    currentPattern.trackParams[t].type = 0;
    
    for (int s = 0; s < MAX_STEPS; s++) {
      currentPattern.steps[t][s].active = false;
      currentPattern.steps[t][s].accent = false;
      currentPattern.steps[t][s].microTiming = 0;
    }
  }
  
  currentPattern.steps[TRACK_KICK][0].active = true;
  currentPattern.steps[TRACK_KICK][4].active = true;
  currentPattern.steps[TRACK_KICK][8].active = true;
  currentPattern.steps[TRACK_KICK][12].active = true;
  
  currentPattern.steps[TRACK_SNARE][4].active = true;
  currentPattern.steps[TRACK_SNARE][12].active = true;
  
  currentPattern.steps[TRACK_HAT][2].active = true;
  currentPattern.steps[TRACK_HAT][6].active = true;
  currentPattern.steps[TRACK_HAT][10].active = true;
  currentPattern.steps[TRACK_HAT][14].active = true;
}

void updateStepInterval() {
  float sixteenthNoteMs = (60000.0f / currentPattern.tempo) / 4.0f;
  stepIntervalMs = sixteenthNoteMs;
}

void setStatusMessage(String msg) {
  statusMessage = msg;
  statusMessageTime = millis();
}

float getStepIntervalForStep(uint8_t stepIndex) {
  float base = stepIntervalMs;
  float swingRatio = constrain(currentPattern.swing, (uint8_t)0, (uint8_t)50) / 100.0f;
  float swingOffset = base * 0.5f * swingRatio;
  float interval = (stepIndex % 2 == 0) ? (base - swingOffset) : (base + swingOffset);
  if (interval < 5.0f) interval = 5.0f;
  return interval;
}

int8_t getStepMicroTiming(uint8_t step) {
  return currentPattern.steps[0][step].microTiming;
}

void setStepMicroTiming(uint8_t step, int8_t value) {
  for (int t = 0; t < NUM_TRACKS; t++) {
    currentPattern.steps[t][step].microTiming = value;
  }
}

void startPlayback(bool recordMode) {
  isPlaying = true;
  isRecording = recordMode;
  playbackStep = 0;
  lastStepTime = millis();
  pendingPlayStart = false;
  tapCount = 0;
  ledState = false;
  if (recordMode) {
    setStatusMessage("Recording");
  } else {
    setStatusMessage("Playing");
  }
}

void stopPlayback() {
  isPlaying = false;
  isRecording = false;
  playbackStep = 0;
  pendingPlayStart = false;
  tapCount = 0;
  digitalWrite(PIN_LED, LOW);
  ledState = false;
  setStatusMessage("Stopped");
}

void adjustTrackParameter(int delta) {
  TrackParameters &tp = currentPattern.trackParams[currentTrack];
  switch (currentTrackParam) {
    case 0: {
      tp.volume = constrain(tp.volume + delta * 0.02f, 0.0f, 1.0f);
      setStatusMessage(String(trackParamNames[currentTrackParam]) + ": " + String((int)(tp.volume * 100)));
      break;
    }
    case 1: {
      tp.tone = constrain(tp.tone + delta * 0.02f, 0.0f, 1.0f);
      setStatusMessage("Tone: " + String((int)(tp.tone * 100)));
      break;
    }
    case 2: {
      tp.decay = constrain(tp.decay + delta * 0.02f, 0.0f, 1.0f);
      setStatusMessage("Decay: " + String((int)(tp.decay * 100)));
      break;
    }
    case 3: {
      int newType = ((int)tp.type + delta) % 4;
      if (newType < 0) newType += 4;
      tp.type = newType;
      setStatusMessage("Type: " + String(tp.type + 1));
      break;
    }
  }
}

void playStep(uint8_t step) {
  bool hasSolo = false;
  for (int t = 0; t < NUM_TRACKS; t++) {
    if (trackStates[t] == STATE_SOLO) {
      hasSolo = true;
      break;
    }
  }
  
  for (int t = 0; t < NUM_TRACKS; t++) {
    if (currentPattern.steps[t][step].active) {
      bool shouldPlay = false;
      
      if (hasSolo) {
        if (trackStates[t] == STATE_SOLO) shouldPlay = true;
      } else {
        if (trackStates[t] != STATE_MUTE) shouldPlay = true;
      }
      
      if (shouldPlay) {
        audioTrigger(
          t,
          currentPattern.steps[t][step].accent,
          currentPattern.trackParams[t].tone,
          currentPattern.trackParams[t].decay,
          currentPattern.trackParams[t].volume,
          currentPattern.trackParams[t].type
        );
      }
    }
  }
  
  if (step % 4 == 0) {
    digitalWrite(PIN_LED, HIGH);
    ledState = true;
    lastLedToggle = millis();
  }
}

void updateSequencer() {
  unsigned long now = millis();
  
  if (ledState && (now - lastLedToggle) > 50) {
    digitalWrite(PIN_LED, LOW);
    ledState = false;
  }
  
  if (pendingPlayStart && ((now - pendingPlayTime) > PLAY_START_DELAY_MS)) {
    startPlayback(false);
  }
  
  if (!isPlaying) return;
  
  float intervalForStep = getStepIntervalForStep(playbackStep);
  int8_t microOffset = getStepMicroTiming(playbackStep);
  float adjustedInterval = intervalForStep + (float)microOffset;
  
  if ((now - lastStepTime) >= (unsigned long)adjustedInterval) {
    playStep(playbackStep);
    
    playbackStep++;
    if (playbackStep >= currentPattern.patternLength) {
      playbackStep = 0;
    }
    
    lastStepTime = now;
  }
}

void drawStepsMode() {
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(trackNames[currentTrack]);
  display.print(" ");
  
  if (trackStates[currentTrack] == STATE_MUTE) {
    display.print("M");
  } else if (trackStates[currentTrack] == STATE_SOLO) {
    display.print("S");
  }
  
  display.setCursor(64, 0);
  display.print(currentPattern.tempo);
  display.print("BPM");
  
  if (isRecording) {
    display.setCursor(110, 0);
    display.print("REC");
  } else if (isPlaying) {
    display.setCursor(110, 0);
    display.print("PLY");
  }
  
  int stepWidth = 7;
  int stepHeight = 10;
  int startY = 12;
  
  for (int i = 0; i < currentPattern.patternLength; i++) {
    int x = (i % 8) * (stepWidth + 1);
    int y = startY + (i / 8) * (stepHeight + 2);
    
    if (i == playbackStep && isPlaying) {
      display.fillRect(x, y, stepWidth, stepHeight, WHITE);
      if (currentPattern.steps[currentTrack][i].active) {
        display.fillRect(x + 1, y + 1, stepWidth - 2, stepHeight - 2, BLACK);
        if (currentPattern.steps[currentTrack][i].accent) {
          display.fillRect(x + 2, y + 2, stepWidth - 4, stepHeight - 4, WHITE);
        }
      }
    } else {
      display.drawRect(x, y, stepWidth, stepHeight, WHITE);
      if (currentPattern.steps[currentTrack][i].active) {
        display.fillRect(x + 2, y + 2, stepWidth - 4, stepHeight - 4, WHITE);
        if (currentPattern.steps[currentTrack][i].accent) {
          display.drawRect(x + 1, y + 1, stepWidth - 2, stepHeight - 2, BLACK);
        }
      }
    }
    
    if (i == currentStep) {
      display.drawRect(x - 1, y - 1, stepWidth + 2, stepHeight + 2, WHITE);
    }
  }
  
  display.setCursor(0, 56);
  display.print("LEN:");
  display.print(currentPattern.patternLength);
  display.print(" SW:");
  display.print(currentPattern.swing);
  display.print("%");
  
  if (statusMessage.length() > 0 && (millis() - statusMessageTime < 2000)) {
    display.fillRect(0, 54, 128, 10, BLACK);
    display.setCursor(0, 56);
    display.print(statusMessage);
  }
}

void drawTempoMode() {
  display.setTextSize(1);
  display.setCursor(30, 0);
  display.print("TEMPO PAGE");
  
  if (tempoParamIndex == 0) {
    display.setTextSize(1);
    display.setCursor(0, 15);
    display.print(">>> Tempo:");
    display.setTextSize(2);
    display.setCursor(30, 28);
    display.print(currentPattern.tempo);
    display.setTextSize(1);
    display.setCursor(48, 45);
    display.print("BPM");
  } else {
    display.setTextSize(1);
    display.setCursor(0, 15);
    display.print(">>> Swing:");
    display.setTextSize(2);
    display.setCursor(40, 28);
    display.print(currentPattern.swing);
    display.setTextSize(1);
    display.setCursor(52, 45);
    display.print("%");
  }
  
  display.setTextSize(1);
  display.setCursor(0, 56);
  display.print("Click: next param");
}

void drawTrackParamsMode() {
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("TRACK: ");
  display.print(trackNames[currentTrack]);
  
  TrackParameters &tp = currentPattern.trackParams[currentTrack];
  
  const char* paramName = trackParamFullNames[currentTrackParam];
  float value = 0.0f;
  
  switch (currentTrackParam) {
    case 0: value = tp.volume; break;
    case 1: value = tp.tone; break;
    case 2: value = tp.decay; break;
    case 3: value = tp.type / 3.0f; break;
  }
  
  display.setCursor(0, 15);
  display.print(">>> ");
  display.print(paramName);
  display.print(":");
  
  int barWidth = 100;
  int barHeight = 8;
  int barY = 35;
  int barFill = (int)(value * barWidth);
  
  display.fillRect(0, barY, barFill, barHeight, WHITE);
  display.drawRect(0, barY, barWidth, barHeight, WHITE);
  
  display.setCursor(0, 50);
  if (currentTrackParam == 3) {
    display.print("Value: ");
    display.print((int)tp.type + 1);
  } else {
    display.print("Value: ");
    display.print((int)(value * 100));
    display.print("%");
  }
  
  display.setCursor(0, 57);
  display.print("Click: next param");
}

void drawUtilityMode() {
  display.setTextSize(1);
  display.setCursor(20, 0);
  display.print("UTILITY");
  
  display.setCursor(0, 15);
  display.print("Pattern: ");
  display.print(currentPatternSlot);
  if (storage.hasPattern(currentPatternSlot)) {
    display.print(" [*]");
  }
  
  display.setCursor(0, 27);
  display.print("Click: Load");
  
  display.setCursor(0, 39);
  display.print("SHIFT+Click: Save");
  
  display.setCursor(0, 51);
  display.print("TRACK+Click: Copy Pat");
  
  display.setCursor(0, 56);
  if (hasPatternClipboard) {
    display.print("PLAY+Click: Paste Pat");
  }
}

void drawDisplay() {
  display.clearDisplay();
  
  switch (currentMode) {
    case MODE_STEPS:
      drawStepsMode();
      break;
    case MODE_TEMPO:
      drawTempoMode();
      break;
    case MODE_TRACK_PARAMS:
      drawTrackParamsMode();
      break;
    case MODE_UTILITY:
      drawUtilityMode();
      break;
  }
  
  display.display();
}

void handleEncoderRotate(int delta) {
  if (delta == 0) return;
  bool shiftPressed = (btn2State == LOW);
  bool trackPressed = (btn1State == LOW);
  bool playPressed = (btn3State == LOW);
  
  if (shiftPressed && !trackPressed && !playPressed) {
    currentPattern.tempo = constrain(currentPattern.tempo + delta, MIN_BPM, MAX_BPM);
    updateStepInterval();
    setStatusMessage("BPM: " + String(currentPattern.tempo));
    return;
  }
  
  if (trackPressed && !shiftPressed) {
    adjustTrackParameter(delta);
    return;
  }
  
  if (playPressed && !shiftPressed) {
    int8_t currentValue = getStepMicroTiming(currentStep);
    int8_t newValue = constrain(currentValue + delta, -10, 10);
    setStepMicroTiming(currentStep, newValue);
    setStatusMessage("Timing: " + String(newValue));
    return;
  }
  
  switch (currentMode) {
    case MODE_STEPS:
      currentStep = (currentStep + delta + currentPattern.patternLength) % currentPattern.patternLength;
      break;
      
    case MODE_TEMPO:
      if (tempoParamIndex == 0) {
        currentPattern.tempo = constrain(currentPattern.tempo + delta, MIN_BPM, MAX_BPM);
        updateStepInterval();
        setStatusMessage("Tempo: " + String(currentPattern.tempo));
      } else {
        int newSwing = constrain(currentPattern.swing + delta, 0, 50);
        currentPattern.swing = newSwing;
        setStatusMessage("Swing: " + String(newSwing) + "%");
      }
      break;
      
    case MODE_TRACK_PARAMS:
      adjustTrackParameter(delta);
      break;
      
    case MODE_UTILITY:
      currentPatternSlot = (currentPatternSlot + delta + NUM_PATTERNS) % NUM_PATTERNS;
      break;
  }
}

void handleEncoderClick() {
  bool shiftPressed = (btn2State == LOW);
  bool trackPressed = (btn1State == LOW);
  bool playPressed = (btn3State == LOW);
  
  switch (currentMode) {
    case MODE_STEPS:
      if (shiftPressed && trackPressed) {
        if (hasTrackClipboard) {
          uint8_t limit = trackClipboardLength;
          if (limit > MAX_STEPS) limit = MAX_STEPS;
          for (int s = 0; s < MAX_STEPS; s++) {
            if (s < limit) {
              currentPattern.steps[currentTrack][s] = trackClipboard[s];
            } else {
              currentPattern.steps[currentTrack][s].active = false;
              currentPattern.steps[currentTrack][s].accent = false;
              currentPattern.steps[currentTrack][s].microTiming = 0;
            }
          }
          setStatusMessage(String(trackNames[currentTrack]) + " pasted");
        } else {
          setStatusMessage("No track copy");
        }
      } else if (!shiftPressed && trackPressed) {
        if (trackStates[currentTrack] == STATE_NORMAL) {
          trackStates[currentTrack] = STATE_MUTE;
          setStatusMessage(String(trackNames[currentTrack]) + " mute");
        } else if (trackStates[currentTrack] == STATE_MUTE) {
          trackStates[currentTrack] = STATE_SOLO;
          setStatusMessage(String(trackNames[currentTrack]) + " solo");
        } else {
          trackStates[currentTrack] = STATE_NORMAL;
          setStatusMessage(String(trackNames[currentTrack]) + " normal");
        }
      } else if (shiftPressed) {
        currentPattern.steps[currentTrack][currentStep].accent = 
          !currentPattern.steps[currentTrack][currentStep].accent;
        setStatusMessage("Accent: " + String(currentPattern.steps[currentTrack][currentStep].accent ? "ON" : "OFF"));
      } else {
        currentPattern.steps[currentTrack][currentStep].active = 
          !currentPattern.steps[currentTrack][currentStep].active;
      }
      break;
      
    case MODE_TEMPO:
      tempoParamIndex = (tempoParamIndex + 1) % 2;
      setStatusMessage(String(tempoParamNames[tempoParamIndex]));
      break;
      
    case MODE_TRACK_PARAMS:
      currentTrackParam = (currentTrackParam + 1) % 4;
      setStatusMessage(String(trackParamFullNames[currentTrackParam]));
      break;
      
    case MODE_UTILITY:
      if (shiftPressed) {
        storage.savePattern(currentPatternSlot, currentPattern);
        setStatusMessage("Saved to slot " + String(currentPatternSlot));
      } else if (trackPressed) {
        patternClipboard = currentPattern;
        hasPatternClipboard = true;
        setStatusMessage("Pattern copied");
      } else if (playPressed && hasPatternClipboard) {
        currentPattern = patternClipboard;
        updateStepInterval();
        setStatusMessage("Pattern pasted");
      } else {
        if (storage.loadPattern(currentPatternSlot, currentPattern)) {
          updateStepInterval();
          setStatusMessage("Loaded slot " + String(currentPatternSlot));
        } else {
          setStatusMessage("Empty slot");
        }
      }
      break;
  }
}

void handleButton1Click() {
  bool shiftPressed = (btn2State == LOW);
  
  if (!shiftPressed && currentMode == MODE_TRACK_PARAMS) {
    currentMode = MODE_STEPS;
    return;
  }
  
  if (shiftPressed) {
    currentMode = MODE_TRACK_PARAMS;
    currentTrackParam = 0;
  } else {
    currentTrack = (currentTrack + 1) % NUM_TRACKS;
  }
}

void handleButton1Long() {
  bool shiftPressed = (btn2State == LOW);
  
  if (shiftPressed && currentMode == MODE_STEPS) {
    for (int s = 0; s < MAX_STEPS; s++) {
      trackClipboard[s] = currentPattern.steps[currentTrack][s];
    }
    trackClipboardLength = currentPattern.patternLength;
    hasTrackClipboard = true;
    setStatusMessage(String(trackNames[currentTrack]) + " copied");
  } else {
    trackStates[currentTrack] = (TrackState)((trackStates[currentTrack] + 1) % 3);
    
    String stateStr = "";
    switch (trackStates[currentTrack]) {
      case STATE_NORMAL: stateStr = "Normal"; break;
      case STATE_MUTE: stateStr = "Mute"; break;
      case STATE_SOLO: stateStr = "Solo"; break;
    }
    setStatusMessage(String(trackNames[currentTrack]) + ": " + stateStr);
  }
}

void handleButton2Click() {
  bool trackPressed = (btn1State == LOW);
  bool playPressed = (btn3State == LOW);
  
  if (trackPressed && playPressed) {
    currentMode = MODE_UTILITY;
    setStatusMessage("Utility mode");
  }
}

void handleButton2Long() {
  if (currentMode == MODE_STEPS) {
    uint8_t lengths[] = {8, 12, 16};
    uint8_t currentIndex = 0;
    for (int i = 0; i < 3; i++) {
      if (currentPattern.patternLength == lengths[i]) {
        currentIndex = i;
        break;
      }
    }
    currentIndex = (currentIndex + 1) % 3;
    currentPattern.patternLength = lengths[currentIndex];
    if (currentStep >= currentPattern.patternLength) {
      currentStep = 0;
    }
    if (playbackStep >= currentPattern.patternLength) {
      playbackStep = 0;
    }
    setStatusMessage("Length: " + String(currentPattern.patternLength));
  }
}

void handleButton3Click() {
  bool shiftPressed = (btn2State == LOW);
  
  if (shiftPressed) {
    if (currentMode == MODE_TEMPO) {
      currentMode = MODE_STEPS;
    } else {
      currentMode = MODE_TEMPO;
      tempoParamIndex = 0;
    }
    return;
  } else {
    if (isPlaying) {
      stopPlayback();
    } else {
      unsigned long now = millis();
      
      if (tapCount > 0 && (now - tapTimes[tapCount - 1]) > TAP_TEMPO_TIMEOUT_MS) {
        tapCount = 0;
      }
      
      if (tapCount > 0 && (now - tapTimes[tapCount - 1]) < TAP_TEMPO_RAPID_MS) {
        if (tapCount < 4) {
          tapTimes[tapCount++] = now;
        } else {
          for (int i = 0; i < 3; i++) {
            tapTimes[i] = tapTimes[i + 1];
          }
          tapTimes[3] = now;
          tapCount = 4;
        }
        
        if (tapCount >= 2) {
          unsigned long totalInterval = 0;
          for (int i = 1; i < tapCount; i++) {
            totalInterval += tapTimes[i] - tapTimes[i - 1];
          }
          unsigned long avgInterval = totalInterval / (tapCount - 1);
          int newTempo = 60000 / avgInterval;
          newTempo = constrain(newTempo, MIN_BPM, MAX_BPM);
          currentPattern.tempo = newTempo;
          updateStepInterval();
          setStatusMessage("Tap: " + String(newTempo) + " BPM");
        }
        
        pendingPlayStart = false;
      } else {
        tapCount = 1;
        tapTimes[0] = now;
        
        pendingPlayStart = true;
        pendingPlayTime = now;
        setStatusMessage("Tap or wait...");
      }
    }
  }
}

void handleButton3Long() {
  if (!isPlaying && !pendingPlayStart) {
    tapCount = 0;
    startPlayback(true);
  }
}

void handleButtons() {
  unsigned long now = millis();
  
  btn1State = digitalRead(PIN_BTN1_TRACK);
  btn2State = digitalRead(PIN_BTN2_SHIFT);
  btn3State = digitalRead(PIN_BTN3_PLAY);
  
  if (btn1Last == HIGH && btn1State == LOW) {
    btn1PressTime = now;
    btn1Long = false;
  }
  if (btn1Last == LOW && btn1State == HIGH) {
    if (!btn1Long) {
      handleButton1Click();
    }
  }
  if (btn1State == LOW && !btn1Long && (now - btn1PressTime > LONG_PRESS_MS)) {
    btn1Long = true;
    handleButton1Long();
  }
  btn1Last = btn1State;
  
  if (btn2Last == HIGH && btn2State == LOW) {
    btn2PressTime = now;
    btn2Long = false;
  }
  if (btn2Last == LOW && btn2State == HIGH) {
    if (!btn2Long) {
      handleButton2Click();
    }
  }
  if (btn2State == LOW && !btn2Long && (now - btn2PressTime > LONG_PRESS_MS)) {
    btn2Long = true;
    handleButton2Long();
  }
  btn2Last = btn2State;
  
  if (btn3Last == HIGH && btn3State == LOW) {
    btn3PressTime = now;
    btn3Long = false;
  }
  if (btn3Last == LOW && btn3State == HIGH) {
    if (!btn3Long) {
      handleButton3Click();
    }
  }
  if (btn3State == LOW && !btn3Long && (now - btn3PressTime > LONG_PRESS_MS)) {
    btn3Long = true;
    handleButton3Long();
  }
  btn3Last = btn3State;
}

void handleEncoder() {
  int32_t currentValue = encoder.getCount();
  int32_t delta = currentValue - lastEncoderValue;
  
  if (delta != 0) {
    handleEncoderRotate(delta);
    lastEncoderValue = currentValue;
  }
  
  static bool lastEncoderBtn = HIGH;
  bool encoderBtn = digitalRead(PIN_ENCODER_SW);
  
  if (lastEncoderBtn == HIGH && encoderBtn == LOW) {
    delay(DEBOUNCE_MS);
    encoderBtn = digitalRead(PIN_ENCODER_SW);
    if (encoderBtn == LOW) {
      handleEncoderClick();
    }
  }
  lastEncoderBtn = encoderBtn;
}

void showSplash() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setCursor(10, 10);
  display.print("ESP32");
  display.setCursor(10, 30);
  display.print("DRUM SEQ");
  display.setTextSize(1);
  display.setCursor(20, 50);
  display.print("OP-1 Style");
  display.display();
  delay(2000);
}

void setup() {
  Serial.begin(115200);
  Serial.println("ESP32 Drum Sequencer Starting...");
  
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("SSD1306 allocation failed");
    while (1) {
      digitalWrite(PIN_LED, !digitalRead(PIN_LED));
      delay(200);
    }
  }
  
  display.setTextColor(WHITE);
  showSplash();
  
  ESP32Encoder::useInternalWeakPullResistors = UP;
  encoder.attachHalfQuad(PIN_ENCODER_A, PIN_ENCODER_B);
  encoder.setCount(0);
  lastEncoderValue = 0;
  
  pinMode(PIN_ENCODER_SW, INPUT_PULLUP);
  pinMode(PIN_BTN1_TRACK, INPUT_PULLUP);
  pinMode(PIN_BTN2_SHIFT, INPUT_PULLUP);
  pinMode(PIN_BTN3_PLAY, INPUT_PULLUP);
  
  storage.begin();
  
  initPattern();
  updateStepInterval();
  
  audioInit();
  
  Serial.println("Ready!");
}

void loop() {
  handleEncoder();
  handleButtons();
  updateSequencer();
  drawDisplay();
  
  delay(10);
}
