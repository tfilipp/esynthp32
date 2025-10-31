#include "storage.hpp"

PatternStorage::PatternStorage() {}

void PatternStorage::begin() {
  prefs.begin("drumseq", false);
}

String PatternStorage::keyForSlot(uint8_t slot) {
  return "pat" + String(slot);
}

bool PatternStorage::savePattern(uint8_t slot, const Pattern &pattern) {
  if (slot >= NUM_PATTERNS) return false;
  
  String key = keyForSlot(slot);
  size_t written = prefs.putBytes(key.c_str(), &pattern, sizeof(Pattern));
  return written == sizeof(Pattern);
}

bool PatternStorage::loadPattern(uint8_t slot, Pattern &pattern) {
  if (slot >= NUM_PATTERNS) return false;
  
  String key = keyForSlot(slot);
  size_t read = prefs.getBytes(key.c_str(), &pattern, sizeof(Pattern));
  return read == sizeof(Pattern);
}

bool PatternStorage::hasPattern(uint8_t slot) {
  if (slot >= NUM_PATTERNS) return false;
  
  String key = keyForSlot(slot);
  return prefs.isKey(key.c_str());
}
