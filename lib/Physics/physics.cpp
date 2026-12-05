#include "physics.h"
#include <math.h>
#include "../../include/entities.h"

// Implementation for circle-wall collision (optionally with velocity)
static void resolveCircleVsWallsImpl(float &x, float &y, float r, float *vx, float *vy) {
  int tx0 = (int)((x - r) / TILE) - 1;
  int tx1 = (int)((x + r) / TILE) + 1;
  int ty0 = (int)((y - r) / TILE) - 1;
  int ty1 = (int)((y + r) / TILE) + 1;
  
  for (int ty = ty0; ty <= ty1; ty++) {
    for (int tx = tx0; tx <= tx1; tx++) {
      if (!isWallTile(tx, ty)) continue;
      
      float wx0 = tx * TILE, wy0 = ty * TILE;
      float wx1 = wx0 + TILE, wy1 = wy0 + TILE;
      float cx = x < wx0 ? wx0 : (x > wx1 ? wx1 : x);
      float cy = y < wy0 ? wy0 : (y > wy1 ? wy1 : y);
      float dx = x - cx, dy = y - cy;
      float d2 = dx * dx + dy * dy;
      if (d2 >= r * r) continue;
      
      float d = sqrtf(d2);
      float nx, ny;
      if (d < 0.0001f) {
        // Center is inside the tile; push along nearest axis
        nx = (tx * TILE + TILE / 2.0f < x) ? 1.0f : -1.0f;
        ny = 0;
        x += nx * r * SOFTNESS;
      } else {
        nx = dx / d;
        ny = dy / d;
        float push = (r - d) * SOFTNESS;
        x += nx * push;
        y += ny * push;
      }
      
      if (vx) {
        float vn = *vx * nx + *vy * ny;
        if (vn < 0) {
          // Reflect velocity off wall with damping
          *vx -= (1.0f + WALL_BOUNCE_DAMPING) * vn * nx;
          *vy -= (1.0f + WALL_BOUNCE_DAMPING) * vn * ny;
        }
      }
    }
  }
}

void resolveCircleVsWalls(float &x, float &y, float r) {
  resolveCircleVsWallsImpl(x, y, r, nullptr, nullptr);
}

void resolvePlayerVsWalls(float &x, float &y, float &vx, float &vy, float r) {
  resolveCircleVsWallsImpl(x, y, r, &vx, &vy);
}

void pushApart(float &ax, float &ay, float am,
               float &bx, float &by, float bm, float minDist) {
  float dx = bx - ax, dy = by - ay;
  float d2 = dx * dx + dy * dy;
  if (d2 >= minDist * minDist) return;
  
  float d = sqrtf(d2);
  float overlap = (minDist - d) * SOFTNESS;
  if (d < 0.001f) { dx = 1; dy = 0; d = 1; }
  
  float totalMass = am + bm;
  float ax_push = overlap * (bm / totalMass) / d;
  float bx_push = overlap * (am / totalMass) / d;
  ax -= dx * ax_push;
  ay -= dy * ax_push;
  bx += dx * bx_push;
  by += dy * bx_push;
}

// External entities (defined in gameplay.cpp)
extern Mob mobs[];
extern Player player;

void resolveEntityPhysics() {
  // Player vs mobs: no push-apart physics for now - mobs die instantly on
  // contact (see updatePlaying), so letting them freely overlap the
  // player keeps that collision check simple and unambiguous.

  // Mob vs mob
  for (int i = 0; i < MAX_MOBS; i++) {
    if (!mobs[i].alive) continue;
    for (int j = i + 1; j < MAX_MOBS; j++) {
      if (!mobs[j].alive) continue;
      pushApart(mobs[i].x, mobs[i].y, 1.0f, mobs[j].x, mobs[j].y, 1.0f, MOB_R * 2);
    }
  }
  
  // Walls
  resolvePlayerVsWalls(player.x, player.y, player.vx, player.vy, PLAYER_R);
  for (int i = 0; i < MAX_MOBS; i++)
    if (mobs[i].alive) resolveCircleVsWalls(mobs[i].x, mobs[i].y, MOB_R);
}
