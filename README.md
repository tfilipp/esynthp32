# ESP32 OP-1 Inspired Drum Sequencer

An OP-1 style drum step sequencer firmware for ESP32 DevKit using SSD1306 OLED display, rotary encoder, and 3 buttons.

## Hardware

- **Board**: ESP32 DevKit (board = esp32dev)
- **Display**: SSD1306 128x64 OLED (I2C)
  - SDA: GPIO21
  - SCL: GPIO22
  - Address: 0x3C
- **Encoder**: Rotary encoder with push button
  - A: GPIO18
  - B: GPIO19
  - SW: GPIO23
- **Buttons**:
  - BTN1 (Track): GPIO16
  - BTN2 (Shift): GPIO17
  - BTN3 (Play/Rec): GPIO27
- **LED**: GPIO2 (blinks on quarter notes)
- **Speaker**: DAC output GPIO25

## Firmware Features

- 16-step sequencer with adjustable pattern length (8/12/16)
- 4 tracks: Kick, Snare, Hat, Percussion
- Transport controls: Play/Stop and Record mode
- OP-1 inspired UI modes: Steps, Tempo, Track Params, Utility
- NVS storage for 8 pattern slots
- Pattern and track copy/paste functionality
- Per-step accents and micro timing adjustments
- Swing timing (0-50%)
- Mute/Solo per track
- Tap tempo
- Audio synthesis for drum voices using DAC output at 22.05 kHz

## Control Reference

### Basic Controls

- **Encoder Rotate**: Navigate steps (Steps mode), adjust values (other modes)
- **Encoder Click**: Toggle step on/off (Steps mode), confirm/cycle parameter (other modes)
- **BTN1 (Track)**: Cycle through tracks (Kick → Snare → Hat → Perc)
- **BTN2 (Shift)**: Hold for secondary functions
- **BTN3 (Play)**: Start/stop playback

### Advanced Controls

#### Steps Mode
- **Encoder Rotate**: Move cursor between steps
- **Encoder Click**: Toggle step on/off for current track
- **SHIFT + Encoder Click**: Toggle accent for current step
- **TRACK + Encoder Rotate**: Adjust current track's volume
- **TRACK + Encoder Click**: Cycle track state (Normal → Mute → Solo)
- **SHIFT + TRACK + Encoder Click**: Paste copied track steps
- **PLAY + Encoder Rotate**: Adjust micro timing for current step (-10 to +10 ms)

#### Transport
- **BTN3 Click**: Play/Stop toggle
- **BTN3 Long Press**: Start recording mode
- **BTN3 Rapid Taps** (when stopped): Tap tempo (requires 2+ taps within 500ms)

#### Mode Switching
- **SHIFT + BTN1**: Enter Track Params mode
- **SHIFT + BTN3**: Enter/exit Tempo mode
- **SHIFT + BTN2 + BTN1 + BTN3**: Enter Utility mode
- **BTN1** (in Track Params): Return to Steps mode

#### Tempo Mode
- **Encoder Rotate**: Adjust tempo (40-240 BPM) or swing (0-50%)
- **Encoder Click**: Cycle between Tempo and Swing parameters
- **SHIFT + Encoder Rotate**: Quick tempo adjust from any mode

#### Track Params Mode
- **Encoder Rotate**: Adjust selected parameter (Volume/Tone/Decay/Type)
- **Encoder Click**: Cycle through parameters
- **TRACK + Encoder Rotate**: Same as normal encoder rotate (adjusts param)

#### Utility Mode
- **Encoder Rotate**: Select pattern slot (0-7)
- **Encoder Click**: Load pattern from slot
- **SHIFT + Encoder Click**: Save current pattern to slot
- **TRACK + Encoder Click**: Copy entire pattern to clipboard
- **PLAY + Encoder Click**: Paste pattern from clipboard

#### Track Copy/Paste
- **BTN1 Long Press + SHIFT** (in Steps mode): Copy current track steps
- **SHIFT + TRACK + Encoder Click** (in Steps mode): Paste track steps

#### Pattern Length
- **BTN2 Long Press** (in Steps mode): Cycle pattern length (8 → 12 → 16)

## Project Structure

- `platformio.ini`: Platform and dependency configuration
- `include/config.h`: Hardware definitions and constants
- `src/main.cpp`: Main application loop, UI rendering, and sequencer logic
- `src/audio.cpp/.hpp`: Audio synthesis and timer handling
- `src/storage.cpp/.hpp`: NVS storage for patterns

## Building and Uploading

### Requirements
- [PlatformIO](https://platformio.org/) Core or VSCode extension

### Commands

Build project:
```bash
pio run
```

Upload to ESP32:
```bash
pio run --target upload
```

Monitor serial output (115200 baud):
```bash
pio device monitor
```

Build and upload in one command:
```bash
pio run --target upload && pio device monitor
```

## UI Overview

### Splash Screen
On boot, shows "ESP32 DRUM SEQ - OP-1 Style" for 2 seconds.

### Steps Mode (Default)
- Header: Current track name, mute/solo indicator, tempo, play/record status
- Grid: 16 steps (or 8/12 based on pattern length)
  - Empty square: inactive step
  - Filled square: active step
  - Double border: active + accent
  - Inverted: currently playing step
  - Thick border: cursor position
- Footer: Pattern length, swing percentage, status messages

### Tempo Mode
- Large display of current tempo or swing value
- Parameter indicator (>>> Tempo: or >>> Swing:)

### Track Params Mode
- Track name header
- Parameter name with arrow indicator
- Progress bar showing current value
- Numeric value display

### Utility Mode
- Pattern slot selector (0-7)
- Asterisk [*] indicates saved pattern exists
- Instructions for Load/Save/Copy/Paste operations

## Wiring Guide

```
ESP32 DevKit → Components

GPIO21 (SDA) → SSD1306 SDA
GPIO22 (SCL) → SSD1306 SCL
         GND → SSD1306 GND
         3V3 → SSD1306 VCC

GPIO18 → Encoder CLK (A)
GPIO19 → Encoder DT (B)
GPIO23 → Encoder SW
     GND → Encoder GND
     3V3 → Encoder VCC

GPIO16 → Button 1 (Track)
GPIO17 → Button 2 (Shift)
GPIO27 → Button 3 (Play/Rec)
    GND → Button common (with pull-ups)

GPIO25 → Speaker/Amplifier Input (DAC)
    GND → Speaker/Amplifier GND

GPIO2 → LED Anode (+)
   GND → LED Cathode (-) via 220Ω resistor
```

## Troubleshooting

**Display not working**: Check I2C address (default 0x3C), SDA/SCL connections, and power supply.

**No audio**: Verify DAC output on GPIO25, check if speaker/amplifier is connected and powered.

**Encoder jumpy**: Adjust encoder type in code (half quad vs full quad) or add hardware debouncing.

**Buttons not responding**: Check pull-up resistors (internal pull-ups enabled by default).

## License

This project is provided for development and experimentation on the ESP32 platform.

---

**Русский / Russian**

# ESP32 Драм-секвенсор в стиле OP-1

Прошивка драм-секвенсора для ESP32 DevKit с OLED-дисплеем SSD1306, энкодером и 3 кнопками.

## Основные возможности

- 16-шаговый секвенсор (длина паттерна: 8/12/16)
- 4 дорожки: Kick, Snare, Hat, Perc
- Сохранение/загрузка 8 паттернов в NVS
- Копирование/вставка паттернов и дорожек
- Акценты и микро-тайминг для каждого шага
- Swing 0-50%, Tempo 40-240 BPM
- Tap tempo, Mute/Solo по дорожкам
- Синтез звука через ЦАП на частоте 22.05 кГц

## Схема подключения

См. раздел "Wiring Guide" выше.

## Сборка

```bash
pio run --target upload
```
