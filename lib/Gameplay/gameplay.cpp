#include "gameplay.h"
#include <Arduboy2.h>
#include <EEPROM.h>
#include <math.h>
#include "world.h"
#include "physics.h"
#include "audio.h"
#include "../Entities/entities_lib.h"

extern Arduboy2 arduboy;

// Cheap approximate natural log via IEEE-754 bit twiddling, instead of
// calling the real logf() - which pulls several hundred bytes of extra
// code out of the AVR math library that nothing else in the project needs.
// Accurate to within a couple percent, which is plenty for a difficulty
// curve (see MOB_SPEED_RAMP_TARGET_SEC in config.h) - we don't need libm
// precision here, just the right logarithmic shape.
static inline float fastLn(float x) {
  union { float f; uint32_t i; } vx = { x };
  float y = (float)vx.i;
  y *= 1.1920928955078125e-7f; // 1 / 2^23
  return (y - 126.94269504f) * 0.6931472f; // log2(x) -> ln(x)
}

// --- Game State ---
GameState state = TITLE;
Player player;
Mob mobs[MAX_MOBS];
Bullet bullets[MAX_BULLETS];
Coin coins[MAX_COINS];
HitFx hitFx[MAX_HITFX];

uint16_t score = 0;
uint16_t highScore = 0;
uint16_t killCount = 0;
uint16_t coinCount = 0;
uint32_t frameCounter = 0;
uint32_t gameStartMillis = 0;
uint16_t lastTimeBonusSec = 0;
uint8_t activeMobCap = START_MOB_CAP;
uint32_t mobRespawnAt[MAX_MOBS] = {0};
float mobSpeedMul = 1.0f;
uint8_t playerHitTimer = 0; // frames left to show the post-hit flash
uint32_t gameOverStartFrame = 0;

uint32_t blastLastFireMillis = 0;
float blastFiredRadius = 0;
uint8_t blastAnimTimer = 0;

uint16_t pauseHoldFrames = 0;
uint16_t titleHoldFrames = 0; // frames A has been held on the title screen

// Camera (used in graphics.cpp)
float camX = 0, camY = 0;

// --- EEPROM Management ---
// Guarded by a magic byte (see config.h) so leftover data from a
// different homebrew game that happened to use the same address doesn't
// get misread as a real high score.
void loadHighScore() {
  uint8_t magic = EEPROM.read(EEPROM_MAGIC_ADDR);
  if (magic != EEPROM_SAVE_MAGIC) {
    // Not ours (either freshly erased EEPROM, or another game's data)
    highScore = 0;
    return;
  }
  EEPROM.get(EEPROM_HIGHSCORE_ADDR, highScore);
}

void saveHighScoreIfNeeded() {
  if (score > highScore) {
    highScore = score;
    EEPROM.update(EEPROM_MAGIC_ADDR, EEPROM_SAVE_MAGIC);
    EEPROM.put(EEPROM_HIGHSCORE_ADDR, highScore);
  }
}

// --- Game Reset ---
void resetGame() {
  wallSeed = frameCounter * 2654435761u + 1;
  player.x = MAP_PX_W / 2.0f;
  player.y = MAP_PX_H / 2.0f;
  player.vx = 0;
  player.vy = 0;
  player.charge = 0;
  player.hp = 100;
  player.cooldown = 0;
  
  camX = player.x - 64;
  camY = player.y - 32;
  
  score = 0;
  playerHitTimer = 0;
  pauseHoldFrames = 0;
  uint32_t now = millis();
  gameStartMillis = now;
  lastTimeBonusSec = 0;
  killCount = 0;
  coinCount = 0;
  
  blastLastFireMillis = now;
  blastAnimTimer = 0;
  activeMobCap = START_MOB_CAP;
  
  for (int i = 0; i < MAX_MOBS; i++) {
    mobs[i].alive = false;
    mobRespawnAt[i] = 0;
  }
  for (int i = 0; i < activeMobCap; i++) spawnMob(i);
  
  for (int i = 0; i < MAX_BULLETS; i++) bullets[i].alive = false;
  for (int i = 0; i < MAX_HITFX; i++) hitFx[i].active = false;
  for (int i = 0; i < MAX_COINS; i++) spawnCoin(i);
  
  state = PLAYING;
}

// --- Auto-Aim System ---
bool computeAimBase(float &outAngle, float &outError) {
  int best = -1;
  float bestD2 = AIM_RANGE * AIM_RANGE;
  
  for (int i = 0; i < MAX_MOBS; i++) {
    if (!mobs[i].alive) continue;
    float dx = mobs[i].x - player.x;
    float dy = mobs[i].y - player.y;
    float d2 = dx * dx + dy * dy;
    if (d2 < bestD2) {
      bestD2 = d2;
      best = i;
    }
  }
  
  float targetX, targetY;
  if (best >= 0) {
    targetX = mobs[best].x;
    targetY = mobs[best].y;
  } else {
    // No mob in range - fall back to the nearest active coin, if any, so
    // there's still something to aim/fire at instead of shots just
    // fizzling with nothing on the field to target
    int bestCoin = -1;
    float bestCoinD2 = 1e9f;
    for (int i = 0; i < MAX_COINS; i++) {
      if (!coins[i].active) continue;
      float dx = coins[i].x - player.x;
      float dy = coins[i].y - player.y;
      float d2 = dx * dx + dy * dy;
      if (d2 < bestCoinD2) {
        bestCoinD2 = d2;
        bestCoin = i;
      }
    }
    if (bestCoin < 0) return false;
    targetX = coins[bestCoin].x;
    targetY = coins[bestCoin].y;
  }
  
  float dx = targetX - player.x;
  float dy = targetY - player.y;
  outAngle = atan2f(dy, dx);
  
  outError = AIM_ERROR_MAX_RAD * (1.0f - player.charge);
  return true;
}

bool autoAim(float &outAngle) {
  float angle, error;
  if (!computeAimBase(angle, error)) return false;
  outAngle = angle + frand(-error, error);
  return true;
}

// --- Firing ---
void fireBullet() {
  float angle;
  if (!autoAim(angle)) return;
  
  for (int i = 0; i < MAX_BULLETS; i++) {
    if (bullets[i].alive) continue;
    
    float speed = 3.6f + player.charge * 3.2f;
    bullets[i].x = player.x;
    bullets[i].y = player.y;
    bullets[i].prevX = player.x;
    bullets[i].prevY = player.y;
    bullets[i].vx = cosf(angle) * speed;
    bullets[i].vy = sinf(angle) * speed;
    bullets[i].dmg = BULLET_DMG_MIN + player.charge * (BULLET_DMG_MAX - BULLET_DMG_MIN);
    bullets[i].alive = true;
    
    playTone((uint16_t)(2200 - player.charge * 900), 35);
    return;
  }
}

// --- Main Game Update ---
void updatePlaying() {
  // Pause input: hold UP+DOWN for ~1 second
  if (arduboy.pressed(UP_BUTTON) && arduboy.pressed(DOWN_BUTTON)) {
    pauseHoldFrames++;
    if (pauseHoldFrames >= PAUSE_HOLD_FRAMES) {
      pauseHoldFrames = 0;
      state = PAUSED;
      playTone(900, 60);
      return;
    }
  } else {
    pauseHoldFrames = 0;
  }

  // Charging a shot (A held) halves your acceleration rather than locking
  // movement out entirely - you can still reposition, just more sluggishly.
  // maxSpeed is untouched, so existing momentum isn't capped mid-charge.
  float accel = arduboy.pressed(A_BUTTON) ? SKATE_ACCEL * CHARGE_ACCEL_MULT : SKATE_ACCEL;
  float maxSpeed = MAX_SKATE_SPEED;

  // Blast cooldown animation
  if (blastAnimTimer > 0) blastAnimTimer--;
  
  // Blast firing - every press of B halves current velocity, whether or
  // not a blast actually fires this time, so mashing B to spam-brake isn't
  // free (and can't be used as a zero-cost way to stop on a dime)
  if (arduboy.justPressed(B_BUTTON)) {
    player.vx *= BLAST_PRESS_VELOCITY_MULT;
    player.vy *= BLAST_PRESS_VELOCITY_MULT;

    float radius = currentBlastRadius();
    if (radius > 0.5f) {
      blastLastFireMillis = millis();
      blastFiredRadius = radius;
      blastAnimTimer = BLAST_ANIM_FRAMES;
      float power = radius / KNOCKBACK_RADIUS;
      playTone((uint16_t)(220 - power * 80), 100 + (uint16_t)(power * 150));
      
      // Push all mobs caught in radius to the edge, and damage them based
      // on how close they were: inner half of the radius = instant kill,
      // outer half = a quarter of a mob's health (same units/carry-through
      // rules as bullet damage)
      for (int i = 0; i < MAX_MOBS; i++) {
        if (!mobs[i].alive) continue;
        float dx = mobs[i].x - player.x, dy = mobs[i].y - player.y;
        float d2 = dx * dx + dy * dy;
        if (d2 > radius * radius) continue;
        
        float d = sqrtf(d2);
        if (d < 0.001f) { dx = 1; d = 1; }
        mobs[i].kbTargetX = player.x + (dx / d) * radius * KNOCKBACK_OVERSHOOT;
        mobs[i].kbTargetY = player.y + (dy / d) * radius * KNOCKBACK_OVERSHOOT;
        mobs[i].kbTimer = KNOCKBACK_TWEEN_FRAMES;

        float blastDmg = (d <= radius * BLAST_KILL_RADIUS_RATIO)
                              ? MOB_MAX_HP
                              : MOB_MAX_HP * BLAST_OUTER_DAMAGE_RATIO;
        damageMob(i, blastDmg);
      }
    }
  }

  // Player movement (skate-like)
  if (arduboy.pressed(LEFT_BUTTON)) player.vx -= accel;
  if (arduboy.pressed(RIGHT_BUTTON)) player.vx += accel;
  if (arduboy.pressed(UP_BUTTON) && !arduboy.pressed(DOWN_BUTTON)) player.vy -= accel;
  if (arduboy.pressed(DOWN_BUTTON) && !arduboy.pressed(UP_BUTTON)) player.vy += accel;

  player.vx *= SKATE_FRICTION;
  player.vy *= SKATE_FRICTION;

  // Cap speed
  float spd = sqrtf(player.vx * player.vx + player.vy * player.vy);
  if (spd > maxSpeed) {
    float k = maxSpeed / spd;
    player.vx *= k;
    player.vy *= k;
  }

  player.x += player.vx;
  player.y += player.vy;
  
  // Map boundaries
  if (player.x < TILE) { player.x = TILE; player.vx = 0; }
  if (player.x > MAP_PX_W - TILE) { player.x = MAP_PX_W - TILE; player.vx = 0; }
  if (player.y < TILE) { player.y = TILE; player.vy = 0; }
  if (player.y > MAP_PX_H - TILE) { player.y = MAP_PX_H - TILE; player.vy = 0; }
  resolvePlayerVsWalls(player.x, player.y, player.vx, player.vy, PLAYER_R);

  if (player.cooldown > 0) player.cooldown--;

  // Shot charging and firing
  if (arduboy.pressed(A_BUTTON)) {
    bool wasMaxed = player.charge >= 1.0f;
    player.charge += CHARGE_RATE;
    if (player.charge > 1.0f) player.charge = 1.0f;
    // A quiet little blip the instant charge first hits max, so you know
    // to let go without having to watch the charge bar
    if (player.charge >= 1.0f && !wasMaxed) playTone(1800, 15);
  } else {
    if (arduboy.justReleased(A_BUTTON) && player.cooldown == 0) {
      fireBullet();
      player.cooldown = FIRE_COOLDOWN_FRAMES;
    }
    player.charge = 0;
  }

  // Difficulty progression
  uint32_t nowMs = millis();
  float elapsedSec = (nowMs - gameStartMillis) / 1000.0f;
  uint8_t wantCap = START_MOB_CAP + (uint8_t)(elapsedSec / SECONDS_PER_NEW_MOB);
  if (wantCap > MAX_MOBS) wantCap = MAX_MOBS;
  if (wantCap > activeMobCap) activeMobCap = wantCap;
  
  for (int i = 0; i < activeMobCap; i++)
    if (!mobs[i].alive && nowMs >= mobRespawnAt[i]) spawnMob(i);
  
  // Logarithmic ramp: steep climb early, flattening out later. k is
  // derived (once, not hand-computed) from the target in config.h -
  // see the comment on MOB_SPEED_RAMP_TARGET_SEC for the full math.
  static const float mobSpeedRampK =
      (MOB_SPEED_TARGET_RATIO * MAX_SKATE_SPEED / MOB_BASE_SPEED - 1.0f) /
      fastLn(1.0f + MOB_SPEED_RAMP_TARGET_SEC);
  mobSpeedMul = 1.0f + mobSpeedRampK * fastLn(1.0f + elapsedSec);

  // Time bonus
  uint16_t elapsedSecInt = (uint16_t)elapsedSec;
  if (elapsedSecInt > lastTimeBonusSec) {
    score += (elapsedSecInt - lastTimeBonusSec) * TIME_BONUS_PER_SEC;
    lastTimeBonusSec = elapsedSecInt;
  }

  // Coin collection
  for (int i = 0; i < MAX_COINS; i++) {
    if (!coins[i].active) continue;
    float dx = player.x - coins[i].x, dy = player.y - coins[i].y;
    float d2 = dx * dx + dy * dy;

    // Magnet: pull coin toward player if close
    if (d2 < (float)(3 * TILE * 3 * TILE) && d2 > 0.01f) {
      float d = sqrtf(d2);
      coins[i].x += (dx / d) * COIN_MAGNET_SPEED;
      coins[i].y += (dy / d) * COIN_MAGNET_SPEED;
      dx = player.x - coins[i].x;
      dy = player.y - coins[i].y;
    }

    if (dx * dx + dy * dy < (PLAYER_R + COIN_R) * (PLAYER_R + COIN_R)) {
      score += COIN_POINTS;
      coinCount++;
      playTone(2400, 70);
      spawnHitFx(coins[i].x, coins[i].y);
      spawnCoin(i);
    }
  }

  // Update entities
  for (int i = 0; i < MAX_MOBS; i++) updateMob(mobs[i]);
  updateBullets();
  resolveEntityPhysics();
  updateHitFx();

  // Mobs die instantly on touching the player, dealing a flat chunk of
  // damage as they go - a swarm of several at once can stack up fast
  bool hitThisFrame = false;
  for (int i = 0; i < MAX_MOBS; i++) {
    if (!mobs[i].alive) continue;
    float dx = player.x - mobs[i].x, dy = player.y - mobs[i].y;
    if (dx * dx + dy * dy < (PLAYER_R + MOB_R) * (PLAYER_R + MOB_R) * 0.9f) {
      mobs[i].alive = false;
      mobRespawnAt[i] = millis() + MOB_RESPAWN_DELAY_MS;
      score += MOB_KILL_POINTS;
      killCount++;
      player.hp -= MOB_CONTACT_DAMAGE;
      hitThisFrame = true;
    }
  }

  if (hitThisFrame) {
    spawnHitFx(player.x, player.y);
    playTone(200, 90);
    playerHitTimer = PLAYER_HIT_FLASH_FRAMES;
  }
  if (playerHitTimer > 0) playerHitTimer--;

  if (player.hp <= 0) {
    player.hp = 0;
    state = GAMEOVER;
    gameOverStartFrame = frameCounter;
    playTone(130, 500);
    saveHighScoreIfNeeded();
  }
}
