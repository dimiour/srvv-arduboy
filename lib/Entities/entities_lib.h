#pragma once

#include "../../include/config.h"
#include "../../include/entities.h"

// Random numbers
uint16_t rnd16();
float frand(float lo, float hi);

// Mob AI update
void updateMob(Mob &m);

// Bullet update and collision
void updateBullets();

// Shared mob damage/death handling - returns leftover damage after a kill
float damageMob(int i, float dmg);

// Hit effect management
void spawnHitFx(float x, float y);
void updateHitFx();

// Coin management
void spawnCoin(int i);

// Spawning
void spawnMob(int i);

// Blast state
float currentBlastRadius();
float visibleBlastRadius(float r);
