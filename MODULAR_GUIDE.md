# Modular Code Organization Guide

## Overview

The original ~1100-line monolithic `main.cpp` has been refactored into 7 modular libraries, each with a clear responsibility.

## File Organization

### Headers (Shared)
```
include/
├── config.h        - 70 lines   - All game constants
└── entities.h      - 48 lines   - Entity struct definitions
```

### Core Source
```
src/
└── main.cpp        - 70 lines   - Just setup() and loop()
```

### Libraries
```
lib/
├── World/          - world.h (11 lines) + world.cpp (27 lines)
├── Physics/        - physics.h (10 lines) + physics.cpp (90 lines)
├── Entities/       - entities_lib.h (20 lines) + entities.cpp (200 lines)
├── Gameplay/       - gameplay.h (40 lines) + gameplay.cpp (350 lines)
├── Graphics/       - graphics.h (10 lines) + graphics.cpp (270 lines)
└── Audio/          - audio.h (7 lines) + audio.cpp (5 lines)
```

**Total: ~1200 lines (slightly more due to headers/comments, but far more organized)**

## Module Dependencies

```
                     config.h
                        ↑
                        │
        ┌───────────────┼───────────────┐
        ↓               ↓               ↓
     entities.h      Audio/          World/
        ↑               ↑               ↑
        │               │               │
        └───────────────┼───────────────┘
                        │
                    Physics/
                        ↑
                        │
                   Entities/
                        ↑
                        │
                   Gameplay/
                        ↑
                        │
                   Graphics/
                        ↑
                        │
                    main.cpp
```

## Key Separation Benefits

### Before (Monolithic)
- 1100+ lines in one file
- Hard to find specific functionality
- Physics mixed with rendering mixed with AI
- Difficult to reuse or test individual systems
- No clear dependency structure

### After (Modular)
- **World**: Just tilemap logic (27 lines)
- **Physics**: Only collision/resolution (90 lines)
- **Entities**: Only entity behavior (200 lines)
- **Gameplay**: Only game logic/state (350 lines)
- **Graphics**: Only rendering (270 lines)
- **Audio**: Only sound (5 lines)

Each module has **one clear responsibility** and minimal dependencies.

## Quick Navigation

| Need to modify... | Go to... |
|-------------------|----------|
| Game difficulty | `include/config.h` (SECONDS_PER_NEW_MOB, MOB_SPEED_TARGET_RATIO, MOB_SPEED_RAMP_TARGET_SEC) |
| Player speed/friction | `include/config.h` (SKATE_ACCEL, MAX_SKATE_SPEED, SKATE_FRICTION) |
| Blast mechanics | `include/config.h` (BLAST_WAIT_SECONDS, etc) or `lib/Gameplay/gameplay.cpp` |
| Mob AI behavior | `lib/Entities/entities.cpp` (updateMob function) |
| Bullet behavior | `lib/Entities/entities.cpp` (updateBullets function) |
| Wall collision | `lib/Physics/physics.cpp` and `lib/World/world.cpp` |
| Circle-circle collision | `lib/Physics/physics.cpp` (pushApart function) |
| Score calculation | `lib/Gameplay/gameplay.cpp` (updatePlaying, scoring logic) |
| UI rendering | `lib/Graphics/graphics.cpp` |
| Screen-space drawing | `lib/Graphics/graphics.cpp` (draw function) |
| World rendering | `lib/Graphics/graphics.cpp` (drawWorld function) |
| Entity rendering | `lib/Graphics/graphics.cpp` (draw function, entity sections) |

## Testing Strategy

You can now test modules independently:

```cpp
// Test physics without game logic
void testPhysics() {
  // Create test circles, call resolveCircleVsWalls, verify results
}

// Test AI without rendering
void testMobAI() {
  // Create test mob, call updateMob, verify position
}

// Test world generation
void testWorldGeneration() {
  // Set wallSeed, verify wall layout is consistent
}
```

## Adding a New Feature

**Example: Add a new power-up type**

1. Add struct to `include/entities.h`:
   ```cpp
   struct PowerUp {
     float x, y;
     uint8_t type;
     bool active;
   };
   ```

2. Add constant to `include/config.h`:
   ```cpp
   #define MAX_POWERUPS 2
   #define POWERUP_DURATION_SEC 10
   ```

3. Add spawn/update logic to `lib/Entities/entities.cpp`

4. Add collision/collection to `lib/Gameplay/gameplay.cpp` (updatePlaying)

5. Add rendering to `lib/Graphics/graphics.cpp` (draw)

6. All changes are **localized** - no touching unrelated code!

## Compilation

PlatformIO automatically:
1. Discovers all `library.json` files in `lib/*/`
2. Includes headers from `include/`
3. Compiles all `.cpp` files
4. Links everything

If you get link errors, it's likely a missing `extern` declaration in a header.

## Code Style

- Each module's `.h` file lists its public API
- Module's `.cpp` file implements that API
- Shared state lives in `lib/Gameplay/gameplay.cpp` as globals
- Other modules `extern` what they need from gameplay.cpp
- No cross-module global state (everything flows through gameplay)

## Performance Impact

The modular structure has **zero runtime overhead** compared to the monolithic version:
- All functions are non-virtual
- No extra indirection
- Compiler inlines aggressively
- Same binary size (or smaller due to better optimization)

The only "cost" is slightly larger object file size during compilation (negligible).

## Future Improvements

Potential next steps for even cleaner architecture:

1. **State Manager**: Separate `GameState` and `state` variables into their own module
2. **Scoring System**: Move all score calculation to dedicated module
3. **Input Handler**: Centralize input polling and button logic
4. **Resource Manager**: Pool bullets/effects/mobs instead of fixed arrays
5. **Event System**: Replace direct function calls with event dispatch
6. **Configuration System**: Load game config from EEPROM instead of #defines

For now, the current structure is a good balance between organization and simplicity.
