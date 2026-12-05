#pragma once

#include <stdint.h>
#include "../../include/config.h"

extern uint32_t wallSeed;

// Check if a tile is part of the boundary
bool isBoundaryTile(int tx, int ty);

// Check if a tile contains a wall
bool isWallTile(int tx, int ty);

// Check if pixel position has a wall
bool isWallAtPx(float px, float py);
