#pragma once

#include <stdint.h>
#include "config.h"

// Game State Enum
enum GameState { TITLE, TIPS, PLAYING, PAUSED, GAMEOVER };

// --- Mob ---
struct Mob {
  float x, y;
  float kbTargetX, kbTargetY;  // knockback blast target position
  uint8_t kbTimer;              // frames of knockback animation
  float strafePhase;            // AI strafing phase
  int8_t strafeDir;             // AI strafing direction
  float hp;                     // 1.0 = one full "mob life" (see config.h)
  bool alive;
};

// --- Bullet ---
struct Bullet {
  float x, y, vx, vy;
  float prevX, prevY;  // for drawing trails
  float dmg;            // in mob-life units, see BULLET_DMG_MIN/MAX
  bool alive;
};

// --- Player ---
struct Player {
  float x, y;
  float vx, vy;        // skate-style velocity
  float charge;        // 0..1
  float hp;            // 0..100
  uint8_t cooldown;    // frames until next shot
};

// --- Coin ---
struct Coin {
  float x, y;
  bool active;
};

// --- Hit Effect (visual feedback) ---
struct HitFx {
  float x, y;
  uint8_t timer;
  bool active;
};
