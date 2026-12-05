#pragma once

#include <stdint.h>
#include "../../include/entities.h"

// Forward declarations
class Arduboy2;

// Game state management
extern GameState state;

// Player state
extern Player player;
extern Mob mobs[];
extern Bullet bullets[];
extern Coin coins[];
extern HitFx hitFx[];

// Scoring
extern uint16_t score;
extern uint16_t highScore;
extern uint16_t killCount;
extern uint16_t coinCount;

// World
extern uint32_t wallSeed;

// Timing
extern uint32_t frameCounter;
extern uint32_t gameStartMillis;
extern uint16_t lastTimeBonusSec;
extern uint8_t activeMobCap;
extern uint32_t mobRespawnAt[];
extern float mobSpeedMul;
extern uint8_t playerHitTimer;
extern uint32_t gameOverStartFrame;
extern uint16_t pauseHoldFrames;
extern uint16_t titleHoldFrames;

// Initialize/Reset
void resetGame();
void loadHighScore();
void saveHighScoreIfNeeded();

// Update
void updatePlaying();



// Blast
extern uint32_t blastLastFireMillis;
extern float blastFiredRadius;
extern uint8_t blastAnimTimer;

// Audio
void playTone(uint16_t freq, uint16_t ms);

// Entity functions
void spawnMob(int i);
void spawnCoin(int i);
void updateMob(Mob &m);
void updateBullets();
void spawnHitFx(float x, float y);
void updateHitFx();
float currentBlastRadius();
float visibleBlastRadius(float r);
void resolveEntityPhysics();
void resolveCircleVsWalls(float &x, float &y, float r);
void resolvePlayerVsWalls(float &x, float &y, float &vx, float &vy, float r);

// Weapons
bool computeAimBase(float &outAngle, float &outError);
bool autoAim(float &outAngle);
void fireBullet();

// Random numbers
uint16_t rnd16();
float frand(float lo, float hi);
