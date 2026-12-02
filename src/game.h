#pragma once
#include "lcd.h"

// Base class of an LCD game. The game advances in steps every period() ms.
// 3 misses = game over. Misses are cleared at 200 and 500 points.
class Game {
public:
  virtual ~Game() {}
  virtual const char* code() const = 0;
  virtual const char* title() const = 0;
  virtual const char* help() const = 0;
  virtual void reset() = 0;               // start a new game
  virtual void step() = 0;                // one logic step
  virtual void press(uint8_t b) = 0;      // B_L1, B_L2, B_R1, B_R2
  virtual void draw(LCD& l) = 0;
  virtual void afterMiss() {}
  virtual bool wantsTouch() const { return false; }   // game reads the touch panel while playing
  virtual void touch(int x, int y, bool down) {}      // finger position (down=false: released)
  virtual bool quietSteps() const { return false; }   // fast games: no tick sound on every step
  virtual uint16_t period() const {
    int p = (modeB ? baseB : baseA) - (int)score * speedK / 2;
    return p < minP ? minP : p;
  }

  void begin(bool b) { modeB = b; score = 0; misses = 0; over = false; freeze = false; reset(); }
  void addScore(int n);
  void miss();

  static int rnd(int n) { return (int)(esp_random() % (uint32_t)n); }
  static bool isLeft(uint8_t b) { return b == B_L1 || b == B_L2; }
  static bool isRight(uint8_t b) { return b == B_R1 || b == B_R2; }
  static bool isUp(uint8_t b) { return b == B_L1 || b == B_R1; }
  // 4 positions: 0 = top left, 1 = bottom left, 2 = top right, 3 = bottom right
  static int quad(uint8_t b) { return b == B_L1 ? 0 : b == B_L2 ? 1 : b == B_R1 ? 2 : 3; }

  bool modeB = false, over = false, freeze = false;
  uint16_t score = 0;
  uint8_t misses = 0;
  uint32_t freezeEnd = 0;
  int baseA = 650, baseB = 450, minP = 180, speedK = 3;
};

#define NUM_GAMES 17
extern Game* const GAMES[NUM_GAMES];
