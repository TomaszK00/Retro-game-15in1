#include "scores.h"
#include <string.h>

namespace scores {
static Preferences* prefs = nullptr;
static Entry tables[NUM_GAMES][2][N];
static char last[NAME_LEN + 1] = "PLAYER";

static void key(char* k, int g, bool b) { snprintf(k, 8, "t%d%c", g, b ? 'b' : 'a'); }

static void save(int g, bool b) {
  char k[8];
  key(k, g, b);
  prefs->putBytes(k, tables[g][b], sizeof(tables[g][b]));
}

void begin(Preferences* p) {
  prefs = p;
  memset(tables, 0, sizeof(tables));
  for (int g = 0; g < NUM_GAMES; g++)
    for (int b = 0; b < 2; b++) {
      char k[8];
      key(k, g, b);
      if (prefs->getBytesLength(k) == sizeof(tables[g][b])) {
        prefs->getBytes(k, tables[g][b], sizeof(tables[g][b]));
        for (int i = 0; i < N; i++) tables[g][b][i].name[NAME_LEN] = 0;
      } else {
        // older firmware kept only one record per game: keep it as the first entry
        char ok[8];
        snprintf(ok, sizeof(ok), "h%d%c", g, b ? 'b' : 'a');
        uint16_t old = prefs->getUShort(ok, 0);
        if (old) { tables[g][b][0].score = old; strcpy(tables[g][b][0].name, "???"); }
      }
    }
  if (prefs->getBytesLength("lname") > 0) {
    prefs->getString("lname", last, sizeof(last));
    last[NAME_LEN] = 0;
  }
}

const Entry* table(int g, bool b) { return tables[g][b]; }
uint16_t best(int g, bool b) { return tables[g][b][0].score; }

int rankFor(int g, bool b, uint16_t s) {
  if (s == 0) return -1;
  for (int i = 0; i < N; i++)
    if (s > tables[g][b][i].score) return i;
  return -1;
}

int insert(int g, bool b, uint16_t s, const char* name) {
  int r = rankFor(g, b, s);
  if (r < 0) return -1;
  Entry* t = tables[g][b];
  for (int i = N - 1; i > r; i--) t[i] = t[i - 1];
  t[r].score = s;
  memset(t[r].name, 0, sizeof(t[r].name));
  strncpy(t[r].name, (name && *name) ? name : "???", NAME_LEN);
  save(g, b);
  return r;
}

void clearAll() {
  memset(tables, 0, sizeof(tables));
  for (int g = 0; g < NUM_GAMES; g++) {
    for (int b = 0; b < 2; b++) {
      save(g, b);
      char ok[8];
      snprintf(ok, sizeof(ok), "h%d%c", g, b ? 'b' : 'a');
      prefs->remove(ok);
    }
  }
}

const char* lastName() { return last; }
void setLastName(const char* n) {
  memset(last, 0, sizeof(last));
  strncpy(last, n, NAME_LEN);
  prefs->putString("lname", last);
}
}  // namespace scores
