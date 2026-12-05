#pragma once

#include <stdint.h>
#include "../../include/entities.h"
#include <Arduboy2.h>

extern Arduboy2 arduboy;

// Text rendering helpers
void printCentered(const __FlashStringHelper *str, int y);
void printCentered(const char *str, int y);

// Drawing primitives
void drawDottedCircle(int cx, int cy, float r);
void drawWorld(int camX, int camY);

// Main draw function
void draw();
