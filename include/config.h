#pragma once

// Game configuration constants

// --- Map / World ---
#define TILE 8
#define MAP_TILES_W 64      // 64*8 = 512 px (4x of 128 screen width)
#define MAP_TILES_H 24      // 24*8 = 192 px (3x of 64 screen height)
#define MAP_PX_W (MAP_TILES_W * TILE)
#define MAP_PX_H (MAP_TILES_H * TILE)

// --- Entity Sizes ---
#define PLAYER_R 3.0f
#define MOB_R 3.0f
#define BULLET_R 1.0f
#define COIN_R 3.0f

// --- Mob Settings ---
#define MAX_MOBS 5
#define MOB_MAX_HP 1.0f  // one full "mob life" - bullet damage is expressed in these units
#define MOB_RESPAWN_DELAY_MS 3000
#define COIN_MAGNET_SPEED 1.1f

// --- Weapon Settings ---
#define MAX_BULLETS 6
#define AIM_RANGE 70.0f
#define CHARGE_RATE (1.0f / 20.0f)
#define FIRE_COOLDOWN_FRAMES 6

// Auto-aim error cone at zero charge, as a half-angle (how far left OR
// right of dead-center an uncharged shot can land) - 45 degrees each way
// is a 90-degree total spread centered on the nearest mob. Tightens
// linearly to a perfectly accurate shot (0) as charge approaches 1.0 -
// see computeAimBase().
#define AIM_ERROR_MAX_RAD (PI / 4.0f)

// Acceleration while charging a shot (A held) is multiplied by this -
// half as responsive rather than fully locked out, so you can still
// reposition mid-charge, just sluggishly. Top speed is unaffected.
#define CHARGE_ACCEL_MULT 0.5f

// Shot damage scales continuously with charge, in units of a mob's full
// health (MOB_MAX_HP = one "mob life"):
//
//   dmg(charge) = BULLET_DMG_MIN + charge * (BULLET_DMG_MAX - BULLET_DMG_MIN)
//
//   dmg(0)   = 0.5  (uncharged tap - half a mob's life, needs 2 hits)
//   dmg(1.0) = 1.5  (full charge - one mob's life plus half of another's,
//                    the leftover carrying through to the next mob it
//                    touches instead of being wasted - see updateBullets)
#define BULLET_DMG_MIN 0.5f
#define BULLET_DMG_MAX 1.5f

// Bullet-vs-mob hit detection gets an extra pixel of forgiveness beyond
// the two circles' physical radii, so a near-miss that passes within a
// pixel of a mob still counts as a hit instead of needing a pixel-perfect
// overlap.
#define BULLET_HIT_MARGIN 1.0f

// --- Scoring ---
#define MOB_KILL_POINTS 2
#define COIN_POINTS 3
#define TIME_BONUS_PER_SEC 1

// --- Difficulty Progression ---
#define START_MOB_CAP 2
#define SECONDS_PER_NEW_MOB 6.0f

// Mob chase speed ramps up over time following a logarithmic curve -
// a steep early climb that gradually flattens out - rather than growing
// linearly forever. The curve is:
//
//   mobSpeedMul(t) = 1 + k * ln(1 + t)
//
// where t is seconds survived. k is solved (at runtime, in gameplay.cpp,
// from the constants below - not hardcoded) so a mob's base chase speed
// (MOB_BASE_SPEED * mobSpeedMul) reaches MOB_SPEED_TARGET_RATIO times the
// player's top skate speed right around MOB_SPEED_RAMP_TARGET_SEC:
//
//   MOB_BASE_SPEED * (1 + k * ln(1 + T)) = TARGET_RATIO * MAX_SKATE_SPEED
//   k = (TARGET_RATIO * MAX_SKATE_SPEED / MOB_BASE_SPEED - 1) / ln(1 + T)
//
// IMPORTANT: this works out to a straight interpolation (in log-time)
// between the starting speed and the target speed:
//
//   speed(t) = BASE + (TARGET_RATIO*MAX_SKATE_SPEED - BASE) * ln(1+t)/ln(1+T)
//
// Because ln(1+t) rises fast and flattens, that fraction hits ~69% of the
// way to target by t=16s when T=60 - REGARDLESS of the baseline. Lowering
// MOB_BASE_SPEED alone just scales the whole curve down a bit; it doesn't
// fix early-game speed by itself. To actually tame the first ~15-20s, the
// TARGET (ratio and/or time) has to come down too, since that's what the
// curve is racing to reach.
//
// With MAX_SKATE_SPEED=1.7, MOB_BASE_SPEED=0.2, TARGET_RATIO=0.8, T=40:
//   target speed = 0.8 * 1.7 = 1.36, target mul = 1.36 / 0.2 = 6.8
//   k = (6.8 - 1) / ln(41) = 5.8 / 3.7136 ~= 1.5618
//   ratio at t=0:  0.12  (was 0.24 before this tuning pass)
//   ratio at t=16: 0.64  (was 0.93 - this was the actual problem)
//   ratio at t=40: 0.80  (the new, lower benchmark - mobs never
//                         consistently outrun the player anymore)
#define MOB_BASE_SPEED 0.2f
#define MOB_SPEED_TARGET_RATIO 0.8f
#define MOB_SPEED_RAMP_TARGET_SEC 40.0f

// Mob side-to-side strafing wobble amplitude, as a multiple of
// MOB_BASE_SPEED (1.2 matches the original design's fixed 0.6f / 0.5f
// ratio) instead of an independent hardcoded value. Both the forward
// chase speed AND the strafe wobble scale with mobSpeedMul, so if strafe
// isn't tied to the same base, shrinking MOB_BASE_SPEED alone forces a
// larger mobSpeedMul to hit the same target - which then blows up the
// (still-unscaled) strafe term into dominating the mob's total velocity.
#define MOB_STRAFE_RATIO 1.2f

// --- EEPROM ---
// EEPROM_STORAGE_SPACE_START (byte 16) is the literal first byte the
// Arduboy2 library hands back to games after its own reserved system area
// (sound flag, unit name/ID, etc. live in bytes 0-15) - which also makes it
// the single most commonly used address, since every tutorial/example
// points straight at it. EEPROM persists across re-flashing real hardware,
// so a cart that previously ran another homebrew game defaulting to that
// same spot would hand us its leftover bytes as our "high score".
// To avoid that collision we: (1) use a deliberately uncommon offset well
// past the obvious starting point, and (2) guard it with a magic byte so
// we can detect (and ignore) data that isn't actually ours, rather than
// just hoping nobody else picked the same address.
#define EEPROM_SAVE_MAGIC 0xA5
#define EEPROM_MAGIC_ADDR (EEPROM_STORAGE_SPACE_START + 487)  // byte 503
#define EEPROM_HIGHSCORE_ADDR (EEPROM_MAGIC_ADDR + 1)          // bytes 504-505 (uint16_t)

// --- Player Movement (Skate-like) ---
#define SKATE_ACCEL 0.13f
#define MAX_SKATE_SPEED 1.7f
#define SKATE_FRICTION 0.985f
#define WALL_BOUNCE_DAMPING 0.3f

// --- Pause ---
#define PAUSE_HOLD_FRAMES 60

// --- Title Screen ---
#define TITLE_HOLD_FRAMES 45  // ~0.75s at 60fps to hold A and start a run

// --- Knockback Blast ---
#define KNOCKBACK_RADIUS 32.0f
#define BLAST_WAIT_SECONDS 5.0f
#define BLAST_BUILD_START_SECONDS 4.0f
#define BLAST_ANIM_FRAMES 4
#define KNOCKBACK_TWEEN_FRAMES 10
#define KNOCKBACK_TWEEN_EASE 0.35f
#define KNOCKBACK_OVERSHOOT 1.45f

// Every press of B halves current velocity (vx/vy *= this), whether or not
// a blast actually fires - so spamming B as a free, instant brake isn't an
// option; mashing it just kills your own momentum over and over.
#define BLAST_PRESS_VELOCITY_MULT 0.5f

// The blast also damages every mob it catches, in two bands based on how
// close they are to the player when it fires: only the inner quarter of
// the radius (right on top of the player) is an instant kill; everything
// else out to the full radius just takes a quarter of a mob's health (in
// the same MOB_MAX_HP units bullets use) and gets knocked back - kept
// deliberately small so most of what the blast catches survives to visibly
// go flying instead of just vanishing.
#define BLAST_KILL_RADIUS_RATIO 0.25f
#define BLAST_OUTER_DAMAGE_RATIO 0.25f

// --- Physics ---
#define SOFTNESS 0.35f

// Mobs die the instant they touch the player instead of grinding away at
// continuous range-zero contact - but each touch now deals a hefty flat
// chunk of damage instead of the old per-second trickle, so bumping into
// one (or getting swarmed by several at once) is genuinely costly.
#define MOB_CONTACT_DAMAGE 20.0f
#define PLAYER_HIT_FLASH_FRAMES 15  // how long the player flashes after being hit

// --- Camera ---
#define CAM_LAG 0.12f

// --- Effects ---
#define MAX_HITFX 6
#define HITFX_LIFE 10
#define MAX_COINS 3

// --- UI ---
#define GAMEOVER_INPUT_DELAY_FRAMES 120
