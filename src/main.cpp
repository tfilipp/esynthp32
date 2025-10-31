#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <driver/dac.h>
#include <ESP32Encoder.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

#define ENCODER_PIN_A 18
#define ENCODER_PIN_B 19
#define ENCODER_BTN 23

#define BUTTON_A_PIN 16
#define BUTTON_B_PIN 17

#define DAC_CHANNEL DAC_CHANNEL_1 // GPIO25

ESP32Encoder encoder;

enum Waveform {
  WAVE_SINE,
  WAVE_SQUARE,
  WAVE_TRIANGLE,
  WAVE_SAW,
  WAVE_NOISE,
  WAVEFORM_COUNT
};

volatile Waveform currentWaveform = WAVE_SINE;
volatile bool playing = false;

#define SEQ_STEPS 8
Waveform sequencer[SEQ_STEPS];
int seqPos = 0;
bool seqPlaying = false;

hw_timer_t * timer = NULL;
portMUX_TYPE timerMux = portMUX_INITIALIZER_UNLOCKED;
volatile int phase = 0;
volatile unsigned int seqStep = 0;

void IRAM_ATTR onTimer() {
  portENTER_CRITICAL_ISR(&timerMux);
  phase++;
  if(phase >= 256) {
    phase = 0;
    if(seqPlaying && seqStep < SEQ_STEPS) {
      currentWaveform = sequencer[seqStep];
      seqStep++;
      if(seqStep >= SEQ_STEPS) seqStep = 0;
    }
  }
  portEXIT_CRITICAL_ISR(&timerMux);
}

uint8_t getWaveSample(Waveform w, int phase) {
  switch(w) {
    case WAVE_SINE:
      return (uint8_t)(127 + 127 * sin(phase * 2 * PI / 256));
    case WAVE_SQUARE:
      return (phase < 128) ? 255 : 0;
    case WAVE_TRIANGLE:
      return (phase < 128) ? (phase * 2) : (255 - (phase - 128) * 2);
    case WAVE_SAW:
      return phase;
    case WAVE_NOISE:
      return rand() % 256;
  }
  return 127;
}

void setup() {
  Serial.begin(115200);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 allocation failed"));
    for(;;);
  }
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0,0);
  display.println(F("Waveform demo ESP32"));
  display.display();

  ESP32Encoder::useInternalWeakPullResistors = UP;
  encoder.attachHalfQuad(ENCODER_PIN_A, ENCODER_PIN_B);
  pinMode(ENCODER_BTN, INPUT_PULLUP);
  pinMode(BUTTON_A_PIN, INPUT_PULLUP);
  pinMode(BUTTON_B_PIN, INPUT_PULLUP);

  dac_output_enable(DAC_CHANNEL);

  timer = timerBegin(0, 80, true);
  timerAttachInterrupt(timer, &onTimer, true);
  timerAlarmWrite(timer, 1000, true); // 1 kHz approx
  timerAlarmEnable(timer);

  for(int i = 0; i < SEQ_STEPS; i++) {
    sequencer[i] = WAVE_SINE;
  }
}

void loop() {
  static int lastPos = 0;
  static bool lastButtonState = HIGH;
  int pos = encoder.getCount();

  if(pos != lastPos) {
    lastPos = pos;
    currentWaveform = static_cast<Waveform>((pos % WAVEFORM_COUNT + WAVEFORM_COUNT) % WAVEFORM_COUNT);
    playing = false;
  }

  bool buttonState = digitalRead(ENCODER_BTN);
  if(lastButtonState == HIGH && buttonState == LOW) {
    playing = !playing;
    seqPlaying = false;
  }
  lastButtonState = buttonState;

  static bool lastButtonA = HIGH;
  static bool lastButtonB = HIGH;
  bool btnA = digitalRead(BUTTON_A_PIN);
  bool btnB = digitalRead(BUTTON_B_PIN);

  if(lastButtonA == HIGH && btnA == LOW) {
    sequencer[seqPos] = static_cast<Waveform>((sequencer[seqPos] + 1) % WAVEFORM_COUNT);
  }
  lastButtonA = btnA;

  if(lastButtonB == HIGH && btnB == LOW) {
    seqPos = (seqPos + 1) % SEQ_STEPS;
  }
  lastButtonB = btnB;

  if(playing) {
    seqPlaying = true;
  }

  uint8_t sample = getWaveSample(currentWaveform, phase);
  dac_output_voltage(DAC_CHANNEL, sample);

  display.clearDisplay();
  display.setCursor(0,0);
  display.print(F("Waveform: "));
  switch(currentWaveform) {
    case WAVE_SINE: display.println(F("Sine")); break;
    case WAVE_SQUARE: display.println(F("Square")); break;
    case WAVE_TRIANGLE: display.println(F("Triangle")); break;
    case WAVE_SAW: display.println(F("Saw")); break;
    case WAVE_NOISE: display.println(F("Noise")); break;
  }
  display.print(F("Playing: "));
  display.println(playing ? F("Yes") : F("No"));
  display.print(F("Seq Step: "));
  display.println(seqPos + 1);
  display.print(F("Seq Wave: "));
  switch(sequencer[seqPos]) {
    case WAVE_SINE: display.println(F("Sine")); break;
    case WAVE_SQUARE: display.println(F("Square")); break;
    case WAVE_TRIANGLE: display.println(F("Triangle")); break;
    case WAVE_SAW: display.println(F("Saw")); break;
    case WAVE_NOISE: display.println(F("Noise")); break;
  }
  display.display();

  delay(50);
}
