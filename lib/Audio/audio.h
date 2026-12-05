#pragma once

#include <stdint.h>
#include <Arduboy2.h>

// Arduboy instance defined in gameplay.cpp
extern Arduboy2 arduboy;

// Play a tone at given frequency for duration in ms
void playTone(uint16_t freq, uint16_t ms);
