#include "audio.h"
#include <Arduboy2.h>

void playTone(uint16_t freq, uint16_t ms) {
  if (arduboy.audio.enabled()) {
    tone(PIN_SPEAKER_1, freq, ms);
  }
}
