#ifndef CONFIG_H
#define CONFIG_H

// Hardware pins
#define PIN_OLED_SDA 21
#define PIN_OLED_SCL 22
#define OLED_ADDRESS 0x3C

#define PIN_ENCODER_A 18
#define PIN_ENCODER_B 19
#define PIN_ENCODER_SW 23

#define PIN_BTN1_TRACK 16
#define PIN_BTN2_SHIFT 17
#define PIN_BTN3_PLAY 27

#define PIN_DAC_OUT 25
#define PIN_LED 2

// Display settings
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

// Sequencer settings
#define MAX_STEPS 16
#define NUM_TRACKS 4
#define NUM_PATTERNS 8

// Audio settings
#define SAMPLE_RATE 22050
#define AUDIO_BUFFER_SIZE 64

// Tempo settings
#define MIN_BPM 40
#define MAX_BPM 240
#define DEFAULT_BPM 120

// Timing constants
#define DEBOUNCE_MS 20
#define LONG_PRESS_MS 500
#define TAP_TEMPO_TIMEOUT_MS 2000
#define TAP_TEMPO_RAPID_MS 500
#define PLAY_START_DELAY_MS 400

// Track names
enum Track {
  TRACK_KICK = 0,
  TRACK_SNARE = 1,
  TRACK_HAT = 2,
  TRACK_PERC = 3
};

// UI Modes
enum UIMode {
  MODE_STEPS = 0,
  MODE_TEMPO,
  MODE_TRACK_PARAMS,
  MODE_UTILITY
};

// Track state
enum TrackState {
  STATE_NORMAL = 0,
  STATE_MUTE,
  STATE_SOLO
};

#endif
