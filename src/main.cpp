// Arduboy Survival Shooter
// Consolidated modular version
// 
// - Player & mobs are circles
// - Scrolling map ~4x screen width, grid of 8px walls
// - Auto-aim that's quite inaccurate and bad against strafing mobs
// - Hold A to charge a shot: builds power/speed/accuracy; while charging,
//   acceleration is halved (sluggish but not fully locked out)
// - Movement is skate-like: slides a long time once you let go of the dpad
// - B is a knockback blast, shown as a dotted circle around the player: it
//   fires instantly at whatever radius is currently showing, then takes
//   ~5s to reappear (fireable early, mid-regrow, for a smaller radius)
// - Player bounces off walls (half the speed survives); squishy push-apart
//   physics otherwise for circle-vs-wall / circle-vs-circle overlaps
// - Hold UP+DOWN together for ~1s to pause

#include <Arduboy2.h>
#include <EEPROM.h>
#include <math.h>

#include "config.h"
#include "entities.h"
#include "world.h"
#include "physics.h"
#include "audio.h"
#include "gameplay.h"
#include "graphics.h"

Arduboy2 arduboy;

void setup() {
  arduboy.begin();
  arduboy.setFrameRate(60);
  loadHighScore();
  state = TITLE;
}

void loop() {
  if (!arduboy.nextFrame()) return;
  arduboy.pollButtons();
  frameCounter++;

  switch (state) {
    case TITLE:
      // Hold A (not just tap) to start - gives the blinking "hold to
      // start" prompt (see draw()) something real to confirm
      if (arduboy.pressed(A_BUTTON)) {
        titleHoldFrames++;
        if (titleHoldFrames >= TITLE_HOLD_FRAMES) {
          titleHoldFrames = 0;
          resetGame();
        }
      } else {
        titleHoldFrames = 0;
      }
      if (arduboy.justPressed(B_BUTTON)) {
        arduboy.audio.toggle();
        arduboy.audio.saveOnOff();
        playTone(1200, 40);
      }
      if (arduboy.justPressed(RIGHT_BUTTON)) {
        state = TIPS;
        playTone(1200, 40);
      }
      break;
    case TIPS:
      if (arduboy.justPressed(A_BUTTON) || arduboy.justPressed(B_BUTTON)) {
        state = TITLE;
        playTone(1200, 40);
      }
      break;
    case PLAYING:
      updatePlaying();
      break;
    case PAUSED:
      if (arduboy.justPressed(A_BUTTON)) {
        state = PLAYING;
        playTone(1100, 60);
      }
      break;
    case GAMEOVER:
      if (frameCounter - gameOverStartFrame >= GAMEOVER_INPUT_DELAY_FRAMES &&
          arduboy.justPressed(A_BUTTON)) {
        state = TITLE;
        playTone(1200, 40);
      }
      break;
  }

  draw();
}
