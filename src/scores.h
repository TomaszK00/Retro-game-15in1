#pragma once
#include <Preferences.h>
#include "game.h"

// Top-10 score tables, one per game and mode (A/B), stored in flash (NVS).
namespace scores {
static const int N = 10;
static const int NAME_LEN = 6;
struct Entry {
  uint16_t score;
  char name[NAME_LEN + 1];
};

void begin(Preferences* p);                         // load all tables
const Entry* table(int game, bool modeB);           // N entries, score 0 = empty
uint16_t best(int game, bool modeB);
int rankFor(int game, bool modeB, uint16_t score);  // 0..N-1, or -1 if it does not qualify
int insert(int game, bool modeB, uint16_t score, const char* name);  // returns rank or -1
void clearAll();
const char* lastName();
void setLastName(const char* name);
}  // namespace scores
