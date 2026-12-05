#include "entities_lib.h"
#include <math.h>
#include <Arduboy2.h>
#include "world.h"
#include "physics.h"
#include "audio.h"

// --- External State (defined in gameplay.cpp) ---
extern Mob mobs[];
extern Bullet bullets[];
extern Player player;
extern Coin coins[];
extern HitFx hitFx[];
extern float mobSpeedMul;
extern uint32_t blastLastFireMillis;
extern float blastFiredRadius;
extern uint8_t blastAnimTimer;
extern uint16_t score;
extern uint16_t killCount;
extern uint32_t mobRespawnAt[];

// Random number generator
uint32_t rngState = 12345;

uint16_t rnd16() {
  rngState = rngState * 1103515245UL + 12345UL;
  return (uint16_t)(rngState >> 16);
}

float frand(float lo, float hi) {
  return lo + (hi - lo) * (rnd16() / 65535.0f);
}

// --- Blast Management ---
float currentBlastRadius() {
  float elapsed = (millis() - blastLastFireMillis) / 1000.0f;
  if (elapsed < BLAST_BUILD_START_SECONDS) return 0;
  if (elapsed >= BLAST_WAIT_SECONDS) return KNOCKBACK_RADIUS;
  float frac = (elapsed - BLAST_BUILD_START_SECONDS) / (BLAST_WAIT_SECONDS - BLAST_BUILD_START_SECONDS);
  return KNOCKBACK_RADIUS * frac;
}

float visibleBlastRadius(float r) {
  if (r >= PLAYER_R) return r;
  return PLAYER_R + (PLAYER_R - r);
}

// --- Spawning ---
void spawnMob(int i) {
  mobs[i].alive = true;
  mobs[i].hp = MOB_MAX_HP;
  mobs[i].kbTimer = 0;
  mobs[i].strafePhase = frand(0, 6.28f);
  mobs[i].strafeDir = (rnd16() & 1) ? 1 : -1;
  
  for (int tries = 0; tries < 20; tries++) {
    float angle = frand(0, 6.283f);
    float dist = frand(40.0f, 90.0f);
    float mx = player.x + cosf(angle) * dist;
    float my = player.y + sinf(angle) * dist;
    if (mx < TILE || mx > MAP_PX_W - TILE || my < TILE || my > MAP_PX_H - TILE) continue;
    if (!isWallAtPx(mx, my)) {
      mobs[i].x = mx;
      mobs[i].y = my;
      return;
    }
  }
  mobs[i].x = player.x;
  mobs[i].y = TILE * 2;
}

void spawnCoin(int i) {
  coins[i].active = true;
  for (int tries = 0; tries < 30; tries++) {
    float cx = frand(TILE * 2, MAP_PX_W - TILE * 2);
    float cy = frand(TILE * 2, MAP_PX_H - TILE * 2);
    if (!isWallAtPx(cx, cy)) {
      coins[i].x = cx;
      coins[i].y = cy;
      return;
    }
  }
  coins[i].x = player.x;
  coins[i].y = player.y;
}

// --- Hit Effects ---
void spawnHitFx(float x, float y) {
  for (int i = 0; i < MAX_HITFX; i++) {
    if (!hitFx[i].active) {
      hitFx[i].active = true;
      hitFx[i].timer = HITFX_LIFE;
      hitFx[i].x = x;
      hitFx[i].y = y;
      return;
    }
  }
}

void updateHitFx() {
  for (int i = 0; i < MAX_HITFX; i++) {
    if (!hitFx[i].active) continue;
    if (hitFx[i].timer == 0) {
      hitFx[i].active = false;
    } else {
      hitFx[i].timer--;
    }
  }
}

// --- Mob AI ---
void updateMob(Mob &m) {
  if (!m.alive) return;

  if (m.kbTimer > 0) {
    // Being shoved by blast - ease toward target position
    m.x += (m.kbTargetX - m.x) * KNOCKBACK_TWEEN_EASE;
    m.y += (m.kbTargetY - m.y) * KNOCKBACK_TWEEN_EASE;
    m.kbTimer--;
    resolveCircleVsWalls(m.x, m.y, MOB_R);
    return;
  }

  float dx = player.x - m.x;
  float dy = player.y - m.y;
  float dist = sqrtf(dx * dx + dy * dy);
  if (dist < 0.001f) dist = 0.001f;
  float nx = dx / dist, ny = dy / dist;

  m.strafePhase += 0.08f;
  float px = -ny, py = nx;  // Perpendicular direction
  float strafeAmt = sinf(m.strafePhase) * m.strafeDir;

  float speed = MOB_BASE_SPEED * mobSpeedMul;
  float strafeSpeed = MOB_BASE_SPEED * MOB_STRAFE_RATIO * mobSpeedMul;
  float vx = nx * speed + px * strafeAmt * strafeSpeed;
  float vy = ny * speed + py * strafeAmt * strafeSpeed;

  // Keep distance when close (orbit behavior)
  if (dist < 20.0f) {
    vx -= nx * 0.4f;
    vy -= ny * 0.4f;
  }

  m.x += vx;
  m.y += vy;
  resolveCircleVsWalls(m.x, m.y, MOB_R);
}

// Applies damage to a mob, playing the appropriate feedback and handling
// death (kill rewards + respawn timer) - shared by bullets and the blast,
// which otherwise duplicate this exact kill-vs-wound branching. Returns
// how much damage was left over after killing it (0 if it survived), so
// bullets can carry that remainder through to whatever they hit next.
float damageMob(int i, float dmg) {
  spawnHitFx(mobs[i].x, mobs[i].y);
  if (dmg >= mobs[i].hp) {
    float leftover = dmg - mobs[i].hp;
    mobs[i].alive = false;
    mobRespawnAt[i] = millis() + MOB_RESPAWN_DELAY_MS;
    score += MOB_KILL_POINTS;
    killCount++;
    playTone(700, 70);
    return leftover;
  }
  mobs[i].hp -= dmg;
  playTone(1400, 25);
  return 0.0f;
}

// --- Bullets ---
void updateBullets() {
  for (int i = 0; i < MAX_BULLETS; i++) {
    if (!bullets[i].alive) continue;
    bullets[i].prevX = bullets[i].x;
    bullets[i].prevY = bullets[i].y;
    bullets[i].x += bullets[i].vx;
    bullets[i].y += bullets[i].vy;
    
    // Out of bounds or hit wall
    if (bullets[i].x < 0 || bullets[i].x > MAP_PX_W ||
        bullets[i].y < 0 || bullets[i].y > MAP_PX_H ||
        isWallAtPx(bullets[i].x, bullets[i].y)) {
      bullets[i].alive = false;
      continue;
    }
    
    // Collision with mobs - BULLET_HIT_MARGIN adds a pixel of forgiveness
    // beyond the two circles' physical radii, so a near-miss within a
    // pixel still registers as a hit
    for (int m = 0; m < MAX_MOBS; m++) {
      if (!mobs[m].alive) continue;
      float dx = bullets[i].x - mobs[m].x;
      float dy = bullets[i].y - mobs[m].y;
      float r = BULLET_R + MOB_R + BULLET_HIT_MARGIN;
      if (dx * dx + dy * dy < r * r) {
        // Leftover damage after a kill carries through with the bullet
        // instead of being wasted, so it keeps flying
        bullets[i].dmg = damageMob(m, bullets[i].dmg);
        if (bullets[i].dmg <= 0.001f) bullets[i].alive = false;
        break;
      }
    }
  }
}
