#include "world.h"
#include <math.h>
#include <stdlib.h>

uint32_t wallSeed = 0;

bool isBoundaryTile(int tx, int ty) {
  return tx <= 0 || tx >= MAP_TILES_W - 1 || ty <= 0 || ty >= MAP_TILES_H - 1;
}

bool isWallTile(int tx, int ty) {
  if (tx < 0 || tx >= MAP_TILES_W || ty < 0 || ty >= MAP_TILES_H) return true;
  if (isBoundaryTile(tx, ty)) return true;
  
  // Keep a clear spawn pocket near the start (map center)
  int cx = MAP_TILES_W / 2, cy = MAP_TILES_H / 2;
  if (abs(tx - cx) < 4 && abs(ty - cy) < 4) return false;
  
  // Seeded pseudo-random scattered pillars (~1 in 16 tiles)
  uint32_t h = (uint32_t)tx * 73856093u ^ (uint32_t)ty * 19349663u ^ wallSeed;
  h ^= h >> 13;
  h *= 0x5bd1e995u;
  h ^= h >> 15;
  return (h % 16) == 0;
}

bool isWallAtPx(float px, float py) {
  return isWallTile((int)(px / TILE), (int)(py / TILE));
}
