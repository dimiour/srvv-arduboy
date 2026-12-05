#pragma once

#include "world.h"

// Resolve circle vs walls (no velocity modification)
void resolveCircleVsWalls(float &x, float &y, float r);

// Resolve player vs walls (with velocity bounce/damping)
void resolvePlayerVsWalls(float &x, float &y, float &vx, float &vy, float r);

// Push two circles apart based on mass weighting
void pushApart(float &ax, float &ay, float am,
               float &bx, float &by, float bm, float minDist);

// Resolve all entity physics (player vs mobs, mob vs mob, walls)
void resolveEntityPhysics();
