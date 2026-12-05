# Project7 Modular Architecture

This document describes the consolidated, modular structure of the Arduboy Survival Shooter codebase.

## Directory Structure

```
Project7/
├── include/              # Shared headers
│   ├── config.h         # All game constants and configuration
│   └── entities.h       # Entity struct definitions (Mob, Bullet, Player, Coin, etc)
├── src/
│   └── main.cpp         # Application entry point (setup/loop)
└── lib/                 # Modular libraries
    ├── World/          # World/tilemap management
    ├── Physics/        # Collision and physics simulation
    ├── Entities/       # Entity AI, spawning, behavior
    ├── Gameplay/       # Core game logic, scoring, state
    ├── Graphics/       # Rendering and UI
    └── Audio/          # Sound effects
```

## Module Responsibilities

### `include/config.h`
Central location for all game constants:
- Map/world dimensions
- Entity sizes and counts
- Physics parameters (friction, bounce damping, etc)
- Weapon settings (charge rate, cooldown)
- Blast mechanics (wait time, animation frames)
- Scoring multipliers
- UI constants

**No dependencies on other modules.**

### `include/entities.h`
Core data structures:
- `GameState` enum (TITLE, TIPS, PLAYING, PAUSED, GAMEOVER)
- `Mob` struct
- `Bullet` struct
- `Player` struct
- `Coin` struct
- `HitFx` struct (visual feedback effects)

**Depends only on:** config.h, stdint.h

### `lib/World/`
World and tilemap management.

**Files:**
- `world.h` - Declarations
- `world.cpp` - Implementation

**Exports:**
- `isBoundaryTile(tx, ty)` - Check if tile is map boundary
- `isWallTile(tx, ty)` - Check if tile has a wall
- `isWallAtPx(px, py)` - Check if pixel position has a wall

**State:**
- `wallSeed` - Pseudo-random seed for wall generation (changes each game)

**Depends on:** config.h

---

### `lib/Physics/`
Collision detection and resolution.

**Files:**
- `physics.h` - Declarations
- `physics.cpp` - Implementation

**Exports:**
- `resolveCircleVsWalls(x, y, r)` - Reposition circle out of walls (no velocity)
- `resolvePlayerVsWalls(x, y, vx, vy, r)` - Reposition player with velocity bounce
- `pushApart(ax, ay, am, bx, by, bm, minDist)` - Separate two circles by mass weighting
- `resolveEntityPhysics()` - Run all entity collision for a frame

**Depends on:** config.h, entities.h, world.h

---

### `lib/Entities/`
Entity AI, spawning, and behavior.

**Files:**
- `entities_lib.h` - Declarations
- `entities.cpp` - Implementation

**Exports:**
- Random numbers: `rnd16()`, `frand(lo, hi)`
- Spawning: `spawnMob(i)`, `spawnCoin(i)`
- Mob AI: `updateMob(mob)`
- Bullets: `updateBullets()`
- Effects: `spawnHitFx(x, y)`, `updateHitFx()`
- Blast: `currentBlastRadius()`, `visibleBlastRadius(r)`

**State:**
- `rngState` - Random number generator seed

**Depends on:** config.h, entities.h, world.h, physics.h, audio.h

---

### `lib/Gameplay/`
Core game loop, state management, and scoring.

**Files:**
- `gameplay.h` - Declarations
- `gameplay.cpp` - Implementation (also contains Arduboy instance)

**Exports:**
- State: `state`, `player`, `mobs[]`, `bullets[]`, `coins[]`, `hitFx[]`
- Scoring: `score`, `highScore`, `killCount`, `coinCount`
- Timing: `frameCounter`, `gameStartMillis`, `lastTimeBonusSec`
- Difficulty: `activeMobCap`, `mobSpeedMul`, `mobRespawnAt[]`
- Blast: `blastLastFireMillis`, `blastFiredRadius`, `blastAnimTimer`
- Management: `loadHighScore()`, `saveHighScoreIfNeeded()`, `resetGame()`
- Update: `updatePlaying()` - Main game update loop
- Weapon: `computeAimBase()`, `autoAim()`, `fireBullet()`
- Camera: `camX`, `camY` (exposed for graphics)

**Key State Variables:**
- Global `Arduboy2 arduboy` instance
- All entity arrays and game variables

**Depends on:** config.h, entities.h, world.h, physics.h, audio.h, entities_lib.h

---

### `lib/Graphics/`
Rendering and UI.

**Files:**
- `graphics.h` - Declarations
- `graphics.cpp` - Implementation

**Exports:**
- Text: `printCentered()` (overloaded for PROGMEM and RAM strings)
- Text: `printRight()`
- Primitives: `drawDottedCircle(cx, cy, r)`
- World: `drawWorld(camX, camY)` - Render tilemap
- Main: `draw()` - Render everything for current game state

**Renders:**
- Title screen with controls
- Tips/help screen
- Game over table with scoring breakdown
- Playing screen with:
  - Tilemap (walls)
  - Coins (as "C" glyphs)
  - Mobs (circles, with off-screen indicators)
  - Bullets (line trails)
  - Hit effects (expanding rings)
  - Player (flashing during damage)
  - Blast indicator (dotted circle)
  - HP bar
  - Charge bar
  - Auto-aim cone indicator
  - Timer display

**Depends on:** config.h, entities.h, world.h, gameplay.h

---

### `lib/Audio/`
Sound effects.

**Files:**
- `audio.h` - Declarations
- `audio.cpp` - Implementation

**Exports:**
- `playTone(freq, ms)` - Play a tone if audio is enabled

**Depends on:** Arduboy2.h (requires extern Arduboy2 from gameplay.cpp)

---

### `src/main.cpp`
Application entry point.

**Responsibilities:**
- Include all necessary headers
- Implement `setup()` - Initialize Arduboy and load high score
- Implement `loop()` - Frame loop with state machine
- State transitions (TITLE → TIPS → PLAYING → PAUSED → GAMEOVER → TITLE)
- Input handling for each state

**Depends on:** All library headers

---

## Data Flow

### Game Loop (60 FPS)
1. `loop()` calls `arduboy.nextFrame()` to wait for frame
2. Poll input with `arduboy.pollButtons()`
3. Increment `frameCounter`
4. Run state-specific logic:
   - **TITLE/TIPS:** Handle menu navigation
   - **PLAYING:** Call `updatePlaying()` → updates player, mobs, bullets, physics
   - **PAUSED:** Wait for resume input
   - **GAMEOVER:** Wait for restart input (with delay)
5. Call `draw()` to render everything
6. `arduboy.display()` to push to screen

### Game State Management
- All game variables live in `gameplay.cpp`
- Each module accesses only what it needs via extern declarations
- `updatePlaying()` orchestrates updates:
  1. Handle input (movement, charging, blasts)
  2. Update player position/velocity
  3. Run difficulty progression
  4. Update entities (mobs, bullets, coins)
  5. Resolve physics
  6. Update effects/status

### Entity Lifecycle
1. **Spawn:** `spawnMob()` / `spawnCoin()` place entity in world
2. **Update:** `updateMob()` runs AI each frame; `updateBullets()` moves bullets and checks collisions
3. **Collision:** `resolveEntityPhysics()` pushes entities apart and bounces off walls
4. **Death:** Mobs die when hit; bullets are removed on impact or out-of-bounds
5. **Effects:** `spawnHitFx()` creates visual feedback for damage

---

## Key Design Decisions

1. **Centralized Config:** All magic numbers live in `config.h` for easy tuning
2. **Struct-based Entities:** Each entity is a simple struct; behavior is in update functions
3. **External Variables:** Global state lives in `gameplay.cpp`; other modules extern what they need
4. **Physics Module:** Separated from gameplay for reusability and clarity
5. **Minimal Coupling:** Modules know about config and core types, but not each other's internals
6. **Graphics Last:** Rendering reads the final state each frame; no feedback to game logic

---

## Adding New Features

**New game mechanic?**
- Constants: Add to `config.h`
- Struct fields: Add to relevant struct in `entities.h`
- Logic: Add to appropriate lib module (e.g., `updatePlaying()` for input handling)

**New entity type?**
- Define struct in `entities.h`
- Create update/spawn functions in `lib/Entities/`
- Add rendering to `lib/Graphics/draw()`
- Add to physics in `lib/Physics/resolveEntityPhysics()`

**New rendering feature?**
- Add draw function to `lib/Graphics/`
- Call from `draw()` at appropriate time

---

## Compilation

The project uses PlatformIO with Arduino framework. Each library has a `library.json` for discovery.

Typical compile flow:
1. Compiler includes `src/main.cpp`
2. Pulls in all headers recursively
3. Compiles all `.cpp` files in `lib/*/` and `src/`
4. Links everything together

No circular dependencies or naming conflicts due to careful include structure.
