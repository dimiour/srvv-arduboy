#include "graphics.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "world.h"
#include "gameplay.h"

// Manual round-to-nearest instead of roundf() - avoids linking the
// separate library routine just for this one spot
static inline int roundToInt(float x) {
  return (int)(x >= 0.0f ? x + 0.5f : x - 0.5f);
}

// --- Text Rendering ---
void printCentered(const __FlashStringHelper *str, int y) {
  uint8_t len = strlen_P((const char *)str);
  int w = len * 6 - 1;
  arduboy.setCursor((128 - w) / 2, y);
  arduboy.print(str);
}

void printCentered(const char *str, int y) {
  uint8_t len = strlen(str);
  int w = len * 6 - 1;
  arduboy.setCursor((128 - w) / 2, y);
  arduboy.print(str);
}

// Prints a fixed-position button label, then the description after it
// right-aligned with a margin (pulled in from the edge to match the
// label's left margin, so the block reads as evenly inset rather than
// hugging the wall) - keeps A:/B:/RIGHT: aligned with each other on the
// left while descriptions stay right-aligned regardless of how long each
// one is. Falls back to a small fixed gap after the label instead of
// overlapping/touching it if a description is long enough that the
// right-aligned position would land on top of (or right up against) it.
static void printLabelThenRight(const __FlashStringHelper *label,
                                 const __FlashStringHelper *desc, int y) {
  const int LABEL_X = 8;
  const int RIGHT_MARGIN = 8;
  const int MIN_GAP = 4;
  arduboy.setCursor(LABEL_X, y);
  arduboy.print(label);

  uint8_t labelLen = strlen_P((const char *)label);
  int labelEndX = LABEL_X + (labelLen * 6 - 1);

  uint8_t len = strlen_P((const char *)desc);
  int w = len * 6 - 1;
  int x = 128 - w - RIGHT_MARGIN;
  if (x < labelEndX + MIN_GAP) x = labelEndX + MIN_GAP;
  arduboy.setCursor(x, y);
  arduboy.print(desc);
}

// --- Primitives ---
void drawDottedCircle(int cx, int cy, float r) {
  if (r < 0.5f) return;
  int points = (int)(r * 1.3f);
  if (points < 8) points = 8;
  if (points > 48) points = 48;
  for (int k = 0; k < points; k += 2) {
    float a = (2.0f * PI) * k / points;
    arduboy.drawPixel(cx + (int)(cosf(a) * r), cy + (int)(sinf(a) * r), WHITE);
  }
}

void drawWorld(int camX, int camY) {
  int tx0 = camX / TILE;
  int tx1 = (camX + 127) / TILE + 1;
  int ty0 = camY / TILE;
  int ty1 = (camY + 63) / TILE + 1;
  
  for (int ty = ty0; ty <= ty1; ty++) {
    for (int tx = tx0; tx <= tx1; tx++) {
      if (!isWallTile(tx, ty)) continue;
      int sx = tx * TILE - camX;
      int sy = ty * TILE - camY;
      
      if (isBoundaryTile(tx, ty)) {
        // Boundary: checkered pattern
        for (int ly = 0; ly < TILE; ly++) {
          for (int lx = 0; lx < TILE; lx++) {
            if (((tx * TILE + lx) + (ty * TILE + ly)) & 1)
              arduboy.drawPixel(sx + lx, sy + ly, WHITE);
          }
        }
      } else {
        // Regular wall: rounded rect
        arduboy.fillRoundRect(sx, sy, TILE, TILE, 2, WHITE);
      }
    }
  }
}

// --- Main Draw ---
void draw() {
  arduboy.clear();
  
  // Camera positioning (with lag) - declared in gameplay.cpp
  extern float camX, camY;
  float targetX = player.x - 64;
  if (targetX < 0) targetX = 0;
  if (targetX > MAP_PX_W - 128) targetX = MAP_PX_W - 128;
  float targetY = player.y - 32;
  if (targetY < 0) targetY = 0;
  if (targetY > MAP_PX_H - 64) targetY = MAP_PX_H - 64;

  camX += (targetX - camX) * CAM_LAG;
  camY += (targetY - camY) * CAM_LAG;

  int icx = (int)camX, icy = (int)camY;

  // --- Title Screen ---
  if (state == TITLE) {
    printCentered(F("SURVIVAL SHOOTER"), 16);
    // A:/B:/RIGHT: labels aligned on the left; descriptions right-aligned.
    // The "hold to start" row blinks while A is actually being held, as
    // feedback that the hold is registering.
    bool holding = titleHoldFrames > 0;
    bool blinkOn = ((frameCounter / 4) & 1) == 0;
    if (!holding || blinkOn) {
      printLabelThenRight(F("A:"), F("hold to start"), 40);
    }
    printLabelThenRight(F("B:"), arduboy.audio.enabled() ? F("toggle sound, ON") : F("toggle sound, OFF"), 48);
    printLabelThenRight(F("RIGHT:"), F("tips & tricks"), 56);
    arduboy.display();
    return;
  }

  // --- Tips Screen ---
  if (state == TIPS) {
    printCentered(F("CONTROLS & TIPS"), 0);
    arduboy.setCursor(0, 8);
    arduboy.print(F("Dpad: skate around"));
    arduboy.setCursor(0, 16);
    arduboy.print(F("Hold A: charge/fire"));
    arduboy.setCursor(0, 24);
    arduboy.print(F("B: knockback blast"));
    arduboy.setCursor(0, 32);
    arduboy.print(F("Up+Down 1s: pause"));
    arduboy.setCursor(0, 40);
    arduboy.print(F("Charge: half accel"));
    arduboy.setCursor(0, 48);
    arduboy.print(F("Coins (C): +10 pts"));
    printCentered(F("A/B: back"), 56);
    arduboy.display();
    return;
  }

  // --- Game Over Screen ---
  if (state == GAMEOVER) {
    char buf[24];
    printCentered(F("GAME OVER"), 0);

    const int TABLE_X = 13;
    // Shared format string (was 3 nearly-identical ones) - saves flash
    sprintf(buf, "%-5s%3ux%3d=%4d", "TIME", lastTimeBonusSec, TIME_BONUS_PER_SEC,
            (int16_t)lastTimeBonusSec * TIME_BONUS_PER_SEC);
    arduboy.setCursor(TABLE_X, 8);
    arduboy.print(buf);

    sprintf(buf, "%-5s%3ux%3d=%4d", "KILLS", killCount, MOB_KILL_POINTS,
            (int16_t)killCount * MOB_KILL_POINTS);
    arduboy.setCursor(TABLE_X, 16);
    arduboy.print(buf);

    sprintf(buf, "%-5s%3ux%3d=%4d", "COINS", coinCount, COIN_POINTS,
            (int16_t)coinCount * COIN_POINTS);
    arduboy.setCursor(TABLE_X, 24);
    arduboy.print(buf);

    bool flashOn = (frameCounter / 15) & 1;
    if (flashOn) {
      sprintf(buf, "TOT%4u  BEST%4u", score, highScore);
    } else {
      sprintf(buf, "TOT      BEST%4u", highScore);
    }
    printCentered(buf, 40);
    // Only show the prompt once A would actually do something - matches
    // the GAMEOVER_INPUT_DELAY_FRAMES gate in main.cpp's loop()
    if (frameCounter - gameOverStartFrame >= GAMEOVER_INPUT_DELAY_FRAMES) {
      printCentered(F("A: continue"), 56);
    }

    arduboy.display();
    return;
  }

  // --- Playing / Paused Screen ---
  drawWorld(icx, icy);

  // Coins
  for (int i = 0; i < MAX_COINS; i++) {
    if (!coins[i].active) continue;
    arduboy.setCursor((int)(coins[i].x - icx) - 2, (int)(coins[i].y - icy) - 3);
    arduboy.print('C');
  }

  // Mobs
  for (int i = 0; i < MAX_MOBS; i++) {
    if (!mobs[i].alive) continue;
    int mx = (int)(mobs[i].x - icx), my = (int)(mobs[i].y - icy);
    if (mx >= -MOB_R && mx < 128 + MOB_R && my >= -MOB_R && my < 64 + MOB_R) {
      arduboy.fillCircle(mx, my, MOB_R, BLACK);
      arduboy.drawCircle(mx, my, MOB_R, WHITE);
    } else {
      // Off-screen indicator
      const int MARGIN = 3;
      float dx = mx - 64.0f, dy = my - 32.0f;
      float scale = 1e9f;
      if (dx != 0) scale = fminf(scale, (64.0f - MARGIN) / fabsf(dx));
      if (dy != 0) scale = fminf(scale, (32.0f - MARGIN) / fabsf(dy));
      arduboy.drawPixel((int)(64 + dx * scale), (int)(32 + dy * scale), WHITE);
    }
  }

  // Bullets: just a thick trail line (no leading circle) - thickness is
  // faked by drawing a second line offset one pixel perpendicular to the
  // bullet's travel direction, so it reads as thick from any angle
  for (int i = 0; i < MAX_BULLETS; i++) {
    if (!bullets[i].alive) continue;
    int bx = (int)(bullets[i].x - icx), by = (int)(bullets[i].y - icy);
    int pbx = (int)(bullets[i].prevX - icx), pby = (int)(bullets[i].prevY - icy);

    float spd = sqrtf(bullets[i].vx * bullets[i].vx + bullets[i].vy * bullets[i].vy);
    int ox = 0, oy = 1; // fallback offset if velocity is ~0
    if (spd > 0.001f) {
      ox = roundToInt(-bullets[i].vy / spd);
      oy = roundToInt(bullets[i].vx / spd);
      if (ox == 0 && oy == 0) oy = 1;
    }

    arduboy.drawLine(pbx, pby, bx, by, WHITE);
    arduboy.drawLine(pbx + ox, pby + oy, bx + ox, by + oy, WHITE);
  }

  // Hit effects
  for (int i = 0; i < MAX_HITFX; i++) {
    if (!hitFx[i].active) continue;
    float t = (HITFX_LIFE - hitFx[i].timer) / (float)HITFX_LIFE;
    int radius = 2 + (int)(t * 7);
    arduboy.drawCircle((int)(hitFx[i].x - icx), (int)(hitFx[i].y - icy), radius, WHITE);
  }

  // Blast indicator
  int ppx = (int)(player.x - icx), ppy = (int)(player.y - icy);
  if (blastAnimTimer > 0) {
    float t = 1.0f - (float)blastAnimTimer / BLAST_ANIM_FRAMES;
    arduboy.fillCircle(ppx, ppy, (int)visibleBlastRadius(blastFiredRadius * t), WHITE);
  } else {
    float r = currentBlastRadius();
    if (r > 0.5f) drawDottedCircle(ppx, ppy, visibleBlastRadius(r));
  }

  // Player (flashes briefly after being hit)
  bool flashOn = ((frameCounter / 4) & 1) == 0;
  if (playerHitTimer > 0 && flashOn) {
    arduboy.fillCircle(ppx, ppy, PLAYER_R, BLACK);
    arduboy.drawCircle(ppx, ppy, PLAYER_R, WHITE);
  } else {
    arduboy.fillCircle(ppx, ppy, PLAYER_R, WHITE);
  }

  // HP bar
  arduboy.fillRect(0, 0, 50, 7, BLACK);
  arduboy.drawRect(1, 1, 48, 5, WHITE);
  int hpW = (int)((player.hp / 100.0f) * 46);
  if (hpW > 0) arduboy.fillRect(2, 2, hpW, 3, WHITE);

  // Charge bar
  arduboy.fillRect(0, 8, 26, 7, BLACK);
  arduboy.drawRect(1, 9, 24, 5, WHITE);
  if (player.cooldown > 0) {
    arduboy.fillRect(2, 10, 22, 3, WHITE);
  } else {
    int chargeW = (int)(player.charge * 22);
    if (chargeW > 0) arduboy.fillRect(2, 10, chargeW, 3, WHITE);
  }

  // Auto-aim indicator - bottom-left corner, clear of the HP/charge bars
  // up top
  float aimAngle, aimError;
  if (state == PLAYING && computeAimBase(aimAngle, aimError)) {
    int gx = 8, gy = 55, gr = 8; // gr is 1px longer than before (was 7)
    int x1 = gx + (int)(cosf(aimAngle - aimError) * gr);
    int y1 = gy + (int)(sinf(aimAngle - aimError) * gr);
    int x2 = gx + (int)(cosf(aimAngle + aimError) * gr);
    int y2 = gy + (int)(sinf(aimAngle + aimError) * gr);
    arduboy.drawLine(gx, gy, x1, y1, WHITE);
    arduboy.drawLine(gx, gy, x2, y2, WHITE);
  }

  // Timer display
  {
    uint16_t mm = lastTimeBonusSec / 60;
    uint8_t ss = lastTimeBonusSec % 60;
    uint8_t mDigits = 1;
    uint16_t t = mm;
    while (t >= 10) { t /= 10; mDigits++; }
    int textW = (mDigits + 1 + 2 + 1) * 6;
    int sx = 126 - textW;
    arduboy.fillRect(sx - 2, 0, 128 - (sx - 2), 9, BLACK);
    arduboy.setCursor(sx, 2);
    arduboy.print(mm);
    arduboy.print('\'');
    if (ss < 10) arduboy.print('0');
    arduboy.print(ss);
    arduboy.print('"');
  }

  if (state == PAUSED) {
    printCentered(F("PAUSED"), 24);
    printCentered(F("A: resume"), 56);
  }

  arduboy.display();
}
