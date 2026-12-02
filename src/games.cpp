// =====================================================================
//  15 LCD games inspired by the mechanics of classic handheld games + 2 bonus arcade games.
//  Graphics and names are original (no copyrighted characters).
// =====================================================================
#include "game.h"
#include <math.h>

void Game::addScore(int n) {
  uint16_t old = score;
  score += n;
  if (score > 999) score = 999;
  if (((old < 200 && score >= 200) || (old < 500 && score >= 500)) && misses) {
    misses = 0;
    snd::bonus();
  } else {
    snd::point();
  }
}

void Game::miss() {
  misses++;
  freeze = true;
  freezeEnd = millis() + 1600;
  if (misses >= 3) over = true;
  snd::miss();
}

static inline int lerpi(int a, int b, int t, int n) { return a + (b - a) * t / n; }
static const float PI_F = 3.14159265f;

// =====================================================================
//  FP-24  CHEF - flip the food with the pan
// =====================================================================
class Chef : public Game {
  static const int NC = 4, NL = 6;
  int8_t lvl[NC], dir[NC], top[NC], dropped = -1, chef = 1;
  bool act[NC];
  static int cx(int c) { return 112 + c * 86; }
  static int ly(int l) { return 256 - l * 34; }
  int arrival(int c) const { return dir[c] < 0 ? lvl[c] : (top[c] - lvl[c]) + top[c]; }
  void food(LCD& l, int c, int y, bool on) {
    int x = cx(c);
    switch (c) {
      case 0: l.rrect(x - 15, y - 6, 30, 12, 6, on); break;                                       // sausage
      case 1: l.ell(x - 4, y, 12, 7, on); l.tri(x + 7, y, x + 16, y - 7, x + 16, y + 7, on); break;  // fish
      case 2: l.circ(x - 5, y, 9, on); l.rect(x + 2, y - 3, 13, 6, on); break;                      // drumstick
      default: l.ell(x, y, 8, 10, on); break;                                                       // egg
    }
  }
public:
  const char* code() const override { return "FP-24"; }
  const char* title() const override { return "Chef"; }
  const char* help() const override {
    return "Flip the food with your pan.\nL1/L2 - left,  R1/R2 - right.\nDon't let anything hit the floor!";
  }
  void reset() override {
    baseA = 560; baseB = 420; minP = 190; speedK = 3;
    chef = 1; dropped = -1;
    for (int c = 0; c < NC; c++) { act[c] = modeB || c < 3; lvl[c] = c + 2; dir[c] = -1; top[c] = 5; }
  }
  void press(uint8_t b) override {
    if (isLeft(b) && chef > 0) chef--;
    else if (isRight(b) && chef < NC - 1) chef++;
    snd::click();
  }
  void step() override {
    if (!act[3] && score >= 40) {
      for (int v = 5; v >= 3; v--) {
        bool ok = true;
        for (int d = 0; d < 3; d++) if (arrival(d) == v) ok = false;
        if (ok) { act[3] = true; lvl[3] = v; dir[3] = -1; top[3] = 5; break; }
      }
    }
    bool tossed[NC] = {false, false, false, false};
    for (int c = 0; c < NC; c++) {
      if (!act[c]) continue;
      if (dir[c] > 0) {
        if (++lvl[c] >= top[c]) dir[c] = -1;
      } else if (--lvl[c] <= 0) {
        lvl[c] = 0;
        if (chef == c) { dir[c] = 1; tossed[c] = true; addScore(1); }
        else { dropped = c; miss(); return; }
      }
    }
    // pick the toss height so two dishes never land at the same moment
    for (int c = 0; c < NC; c++) {
      if (!tossed[c]) continue;
      int opt[3] = {3, 4, 5};
      for (int i = 2; i > 0; i--) { int j = rnd(i + 1); int t = opt[i]; opt[i] = opt[j]; opt[j] = t; }
      top[c] = opt[0];
      for (int o = 0; o < 3; o++) {
        bool ok = true;
        for (int d = 0; d < NC; d++)
          if (d != c && act[d] && arrival(d) == 2 * opt[o]) ok = false;
        if (ok) { top[c] = opt[o]; break; }
      }
    }
  }
  void afterMiss() override {
    if (dropped >= 0) { lvl[dropped] = 5; dir[dropped] = -1; top[dropped] = 5; dropped = -1; }
  }
  void draw(LCD& l) override {
    l.Drect(0, 312, 480, 4);
    l.Drect(30, 56, 420, 3);
    for (int c = 0; c < NC; c++)
      for (int v = 0; v < NL; v++) food(l, c, ly(v), act[c] && lvl[c] == v && dropped != c);
    for (int c = 0; c < NC; c++) food(l, c, 300, dropped == c);
    for (int c = 0; c < NC; c++) {
      bool on = chef == c;
      int x = cx(c);
      l.person(x - 30, 310, on, 2, 1);
      l.rrect(x - 18, 268, 36, 6, 3, on);
    }
  }
};

// =====================================================================
//  EG-26  EGGS  /  MC-25  PIPE EGGS  - catch eggs from 4 chutes
// =====================================================================
class Egg : public Game {
  bool pipes;
  bool e[4][5];
  int8_t pos = 0, broken = -1;
  static void ept(int c, int k, int& x, int& y) {
    bool r = c >= 2, bt = c & 1;
    int sx = r ? 438 : 42, ex = r ? 330 : 150, sy = bt ? 196 : 104;
    x = lerpi(sx, ex, k, 4);
    y = lerpi(sy, sy + 44, k, 4);
  }
  static void bpt(int c, int& x, int& y) { x = (c >= 2) ? 292 : 188; y = (c & 1) ? 262 : 170; }
public:
  explicit Egg(bool p) : pipes(p) {}
  const char* code() const override { return pipes ? "MC-25" : "EG-26"; }
  const char* title() const override { return pipes ? "Pipe Eggs" : "Eggs"; }
  const char* help() const override {
    return "Catch the eggs in your basket.\nL1 top left,   L2 bottom left\nR1 top right,  R2 bottom right";
  }
  void reset() override {
    baseA = pipes ? 520 : 580; baseB = pipes ? 380 : 420; minP = 170; speedK = 3;
    memset(e, 0, sizeof(e));
    pos = 0; broken = -1;
  }
  void press(uint8_t b) override { pos = quad(b); snd::click(); }
  void step() override {
    for (int c = 0; c < 4; c++)
      if (e[c][4]) {
        e[c][4] = false;
        if (pos == c) addScore(1);
        else { broken = c < 2 ? 0 : 1; miss(); return; }
      }
    for (int c = 0; c < 4; c++) {
      for (int k = 4; k > 0; k--) e[c][k] = e[c][k - 1];
      e[c][0] = false;
    }
    int cnt = 0;
    for (int c = 0; c < 4; c++) for (int k = 0; k < 5; k++) cnt += e[c][k];
    int target = 1 + score / (pipes ? 20 : 25) + (modeB ? 1 : 0);
    if (target > 4) target = 4;
    if (cnt < target && rnd(100) < 65) e[rnd(4)][0] = true;  // at most 1 new egg per step
  }
  void afterMiss() override { memset(e, 0, sizeof(e)); broken = -1; }
  void draw(LCD& l) override {
    l.Drect(0, 317, 480, 3);
    for (int c = 0; c < 4; c++) {
      int x0, y0, x1, y1;
      ept(c, 0, x0, y0); ept(c, 4, x1, y1);
      l.Dline(x0, y0 + 13, x1, y1 + 13, 2.5f);
      if (pipes) {
        if (c >= 2) l.Drect(x0 + 8, y0 - 12, 34, 24); else l.Drect(x0 - 42, y0 - 12, 34, 24);
      } else {
        int hx = c >= 2 ? x0 + 22 : x0 - 22;
        l.Dell(hx, y0 - 2, 15, 11);
        l.Dcirc(hx + (c >= 2 ? -10 : 10), y0 - 14, 6);
      }
      for (int k = 0; k < 5; k++) { int x, y; ept(c, k, x, y); l.ell(x, y, 7, 9, e[c][k]); }
    }
    l.person(240, 316, true, 3);
    for (int c = 0; c < 4; c++) {
      int bx, by;
      bpt(c, bx, by);
      bool on = pos == c;
      l.line(240 + (c >= 2 ? 7 : -7), 283, bx, by + 8, on, 2.5f);
      l.rrect(bx - 16, by, 32, 16, 4, on);
    }
    l.ell(110, 306, 13, 5, broken == 0); l.tri(100, 302, 108, 290, 114, 302, broken == 0);
    l.ell(370, 306, 13, 5, broken == 1); l.tri(366, 302, 372, 290, 380, 302, broken == 1);
  }
};

// =====================================================================
//  FR-27  FIRE - bounce jumpers on the stretcher to the ambulance
// =====================================================================
class Fire : public Game {
  static const int N = 18;
  int16_t px[N], py[N];
  int8_t jp[6];
  int8_t tramp = 1, fallen = -1;
  static int bx(int b) { return 140 + b * 110; }
  void build() {
    int i = 0;
    px[i] = 80; py[i] = 96; i++;
    for (int t = 1; t <= 4; t++) { float f = t / 4.0f; px[i] = 80 + (140 - 80) * t / 4; py[i] = 96 + (int)(164 * f * f); i++; }
    for (int b = 0; b < 2; b++)
      for (int t = 1; t <= 5; t++) { px[i] = bx(b) + 110 * t / 5; py[i] = 260 - (int)lroundf(140 * sinf(PI_F * t / 5)); i++; }
    for (int t = 1; t <= 3; t++) { px[i] = 360 + 72 * t / 3; py[i] = 260 - (int)lroundf(70 * sinf(PI_F * t / 4)); i++; }
  }
public:
  Fire() { build(); }
  const char* code() const override { return "FR-27"; }
  const char* title() const override { return "Fire"; }
  const char* help() const override {
    return "Bounce the jumpers to the ambulance.\nL1/L2 - left,  R1/R2 - right.\nEvery bounce = 1 point.";
  }
  void reset() override {
    baseA = 520; baseB = 400; minP = 180; speedK = 3;
    tramp = 1; fallen = -1;
    for (int j = 0; j < 6; j++) jp[j] = -1;
  }
  void press(uint8_t b) override {
    if (isLeft(b) && tramp > 0) tramp--;
    else if (isRight(b) && tramp < 2) tramp++;
    snd::click();
  }
  void step() override {
    for (int j = 0; j < 6; j++) {
      if (jp[j] < 0) continue;
      if (++jp[j] >= N) { jp[j] = -1; continue; }
      for (int b = 0; b < 3; b++)
        if (jp[j] == 4 + b * 5) {
          if (tramp == b) addScore(1);
          else { fallen = b; jp[j] = -1; miss(); return; }
        }
    }
    int cnt = 0; bool block = false;
    for (int j = 0; j < 6; j++)
      if (jp[j] >= 0) { cnt++; if (jp[j] == 5 || jp[j] == 10 || jp[j] < 3) block = true; }
    int target = 1 + score / 30 + (modeB ? 1 : 0);
    if (target > 5) target = 5;
    if (!block && cnt < target && rnd(100) < 50)
      for (int j = 0; j < 6; j++) if (jp[j] < 0) { jp[j] = 0; break; }
  }
  void afterMiss() override { fallen = -1; }
  void draw(LCD& l) override {
    l.Dbox(0, 66, 66, 254, 3);
    for (int r = 0; r < 4; r++) l.Dbox(14, 84 + r * 56, 38, 30, 2);
    l.Dtri(6, 66, 22, 40, 30, 66); l.Dtri(28, 66, 42, 46, 56, 66);
    l.Dbox(412, 206, 66, 50, 3); l.Drect(440, 216, 10, 30); l.Drect(430, 226, 30, 10);
    l.Dcirc(426, 262, 8); l.Dcirc(464, 262, 8);
    l.Drect(0, 317, 480, 3);
    for (int i = 0; i < N; i++) {
      bool on = false;
      for (int j = 0; j < 6; j++) if (jp[j] == i) on = true;
      l.mini(px[i], py[i] + 10, on);
    }
    for (int b = 0; b < 3; b++) {
      bool on = tramp == b;
      l.rect(bx(b) - 32, 272, 64, 6, on);
      l.person(bx(b) - 38, 316, on, 1);
      l.person(bx(b) + 38, 316, on, 1);
      l.rrect(bx(b) - 14, 304, 28, 8, 3, fallen == b);
      l.circ(bx(b) + 20, 307, 5, fallen == b);
    }
  }
};

// =====================================================================
//  ID-29  FORT DEFENCE - repel attackers from 4 sides
// =====================================================================
class Fort : public Game {
  int8_t att[4];
  int8_t pp = 0, fire = -1;
  static void apt(int c, int k, int& x, int& y) { bool r = c >= 2; x = r ? 452 - k * 40 : 28 + k * 40; y = (c & 1) ? 304 : 180; }
  static void ppt(int c, int& x, int& y) { x = c >= 2 ? 292 : 188; y = (c & 1) ? 304 : 180; }
public:
  const char* code() const override { return "ID-29"; }
  const char* title() const override { return "Fort Defence"; }
  const char* help() const override {
    return "Stop the attackers with torches.\nL1/L2/R1/R2 = 4 posts (strike).\nEarly strike = 2 points.";
  }
  void reset() override {
    baseA = 430; baseB = 330; minP = 160; speedK = 2;
    for (int c = 0; c < 4; c++) att[c] = -1;
    pp = 0; fire = -1;
  }
  void press(uint8_t b) override {
    int c = quad(b);
    pp = c;
    if (att[c] == 3) { addScore(1); att[c] = -1; }
    else if (att[c] == 2) { addScore(2); att[c] = -1; }
    else snd::click();
  }
  void step() override {
    int act[4], n = 0, emp[4], ne = 0;
    for (int c = 0; c < 4; c++) { if (att[c] >= 0) act[n++] = c; else emp[ne++] = c; }
    int target = 1 + score / 25 + (modeB ? 1 : 0);
    if (target > 4) target = 4;
    if (n < target && ne > 0 && (n == 0 || rnd(100) < 45)) {
      att[emp[rnd(ne)]] = 0;
    } else if (n > 0) {
      int c = act[rnd(n)];
      if (att[c] == 3) { fire = c; att[c] = -1; miss(); return; }
      att[c]++;
    }
  }
  void afterMiss() override { fire = -1; }
  void draw(LCD& l) override {
    l.Dbox(212, 90, 56, 230, 3);
    l.Drect(206, 82, 68, 8);
    for (int i = 0; i < 4; i++) l.Drect(208 + i * 18, 70, 10, 12);
    l.Drect(150, 181, 180, 4);
    l.Drect(0, 181, 170, 3); l.Drect(310, 181, 170, 3);
    l.Drect(0, 317, 480, 3);
    for (int c = 0; c < 4; c++) {
      for (int k = 0; k < 4; k++) {
        int x, y; apt(c, k, x, y);
        bool on = att[c] == k;
        l.mini(x, y, on);
        l.circ(x + (c >= 2 ? -11 : 11), y - 24, 4, on);
      }
      int x, y; ppt(c, x, y);
      int f = c >= 2 ? 1 : -1;
      bool on = pp == c;
      l.person(x, y, on, 2, f);
      l.line(x + 18 * f, y - 30, x + 30 * f, y - 48, on, 3);
      int fx = c >= 2 ? 262 : 218;
      l.tri(fx - 11, y - 2, fx + 11, y - 2, fx, y - 30, fire == c);
    }
  }
};

// =====================================================================
//  MH-06  MANHOLE - cover the holes under walkers
// =====================================================================
class Manhole : public Game {
  bool tp[9], bt[9];
  int8_t cover = 0, fall = -1;
  static int X(int i) { return 30 + i * 52; }
  static const int TY = 126, BY = 230;
  static int holeOf(bool top, int i) { return i == 2 ? (top ? 0 : 1) : (top ? 2 : 3); }
  static int HX(int h) { return (h == 0 || h == 1) ? X(2) : X(6); }
  static int HY(int h) { return (h == 0 || h == 2) ? TY : BY; }
public:
  const char* code() const override { return "MH-06"; }
  const char* title() const override { return "Manhole"; }
  const char* help() const override {
    return "Hold the lid over the open hole.\nL1 top left,   L2 bottom left\nR1 top right,  R2 bottom right";
  }
  void reset() override {
    baseA = 600; baseB = 460; minP = 200; speedK = 3;
    memset(tp, 0, sizeof(tp)); memset(bt, 0, sizeof(bt));
    cover = 0; fall = -1;
  }
  void press(uint8_t b) override { cover = quad(b); snd::click(); }
  void step() override {
    for (int i = 8; i > 0; i--) tp[i] = tp[i - 1];
    tp[0] = false;
    for (int i = 0; i < 8; i++) bt[i] = bt[i + 1];
    bt[8] = false;
    const int hs[2] = {2, 6};
    for (int k = 0; k < 2; k++) {
      int i = hs[k];
      if (tp[i]) { if (cover == holeOf(true, i)) addScore(1); else { tp[i] = false; fall = holeOf(true, i); miss(); return; } }
      if (bt[i]) { if (cover == holeOf(false, i)) addScore(1); else { bt[i] = false; fall = holeOf(false, i); miss(); return; } }
    }
    bool busy[10] = {false};
    int cnt = 0;
    for (int i = 0; i < 9; i++) {
      if (tp[i]) { cnt++; if (i < 2) busy[2 - i] = true; if (i < 6) busy[6 - i] = true; }
      if (bt[i]) { cnt++; if (i > 6) busy[i - 6] = true; if (i > 2) busy[i - 2] = true; }
    }
    int target = 2 + score / 20 + (modeB ? 2 : 0);
    if (target > 6) target = 6;
    if (cnt < target && rnd(100) < 45 && !busy[2] && !busy[6]) {
      if (rnd(2)) { if (!tp[1]) tp[0] = true; }
      else { if (!bt[7]) bt[8] = true; }
    }
  }
  void afterMiss() override { fall = -1; }
  void draw(LCD& l) override {
    for (int r = 0; r < 2; r++) {
      int y = r ? BY : TY;
      l.Drect(0, y + 1, X(2) - 20, 5);
      l.Drect(X(2) + 20, y + 1, X(6) - X(2) - 40, 5);
      l.Drect(X(6) + 20, y + 1, 480 - X(6) - 20, 5);
    }
    l.Drect(0, 317, 480, 3);
    for (int i = 0; i < 9; i++) { l.mini(X(i), TY, tp[i]); l.mini(X(i), BY, bt[i]); }
    for (int h = 0; h < 4; h++) {
      int x = HX(h), y = HY(h);
      l.rect(x - 20, y + 1, 40, 5, cover == h);
      l.person(x, y + 58, cover == h, 1);
      bool f = fall == h;
      l.circ(x + 30, y + 44, 5, f);
      l.line(x + 30, y + 38, x + 26, y + 16, f, 1.8f);
      l.line(x + 30, y + 38, x + 36, y + 16, f, 1.8f);
    }
  }
};

// =====================================================================
//  MB-108  JUGGLER - juggle balls between 3 positions
// =====================================================================
class Juggler : public Game {
  struct Ball { int8_t from, to, t; bool act; };
  Ball b[3];
  int8_t pos = 1, drop = -1;
  static const int N = 6;
  static int PX(int p) { return 150 + p * 90; }
  static void bp(int from, int to, int t, int& x, int& y) {
    x = lerpi(PX(from), PX(to), t, N);
    y = 250 - (int)lroundf(150 * sinf(PI_F * t / N));
  }
  void init() {
    for (int i = 0; i < 3; i++) b[i].act = false;
    if (modeB) { b[0] = Ball{1, 0, 0, true}; b[1] = Ball{2, 1, 2, true}; b[2] = Ball{1, 2, 4, true}; }
    else { b[0] = Ball{1, 0, 0, true}; b[1] = Ball{1, 2, 3, true}; }
  }
public:
  const char* code() const override { return "MB-108"; }
  const char* title() const override { return "Juggler"; }
  const char* help() const override {
    return "Catch the balls and toss them on.\nL1/L2 - left,  R1/R2 - right.\nGame B: three balls.";
  }
  void reset() override { baseA = 520; baseB = 440; minP = 200; speedK = 2; pos = 1; drop = -1; init(); }
  void press(uint8_t bt) override {
    if (isLeft(bt) && pos > 0) pos--;
    else if (isRight(bt) && pos < 2) pos++;
    snd::click();
  }
  void step() override {
    for (int i = 0; i < 3; i++) {
      if (!b[i].act) continue;
      if (++b[i].t >= N) {
        if (pos == b[i].to) {
          addScore(1);
          int f = b[i].to;
          b[i].from = f;
          b[i].to = (f == 1) ? (rnd(2) ? 0 : 2) : 1;
          b[i].t = 0;
        } else { drop = b[i].to; miss(); return; }
      }
    }
  }
  void afterMiss() override { drop = -1; init(); }
  void draw(LCD& l) override {
    l.Drect(0, 317, 480, 3);
    for (int a = 0; a < 2; a++)
      for (int t = 1; t < N; t++) {
        bool on = false;
        for (int i = 0; i < 3; i++) {
          if (!b[i].act || b[i].t == 0) continue;
          int lo = b[i].from < b[i].to ? b[i].from : b[i].to;
          int tt = b[i].from < b[i].to ? b[i].t : N - b[i].t;
          if (lo == a && tt == t) on = true;
        }
        int x, y; bp(a, a + 1, t, x, y);
        l.circ(x, y, 9, on);
      }
    for (int p = 0; p < 3; p++) {
      bool on = false;
      for (int i = 0; i < 3; i++) if (b[i].act && b[i].t == 0 && b[i].from == p) on = true;
      int x, y; bp(p, p, 0, x, y);
      l.circ(x, y, 9, on);
      l.person(PX(p), 316, pos == p, 1);
      l.circ(PX(p) + 34, 307, 9, drop == p);
    }
  }
};

// =====================================================================
//  ML-102  CEMENT PLANT - pass cement through the hoppers
// =====================================================================
class Cement : public Game {
  int8_t lv[4];          // 0 top left, 1 bottom left, 2 top right, 3 bottom right
  bool belt[2][3];
  int8_t pp = 0, spill = -1, truck[2] = {0, 0};
  static int HX(int c) { return c >= 2 ? 300 : 120; }
  static int HY(int c) { return (c & 1) ? 192 : 88; }
  static int PXp(int c) { return c >= 2 ? 272 : 208; }
  static int PY(int c) { return (c & 1) ? 262 : 158; }
public:
  const char* code() const override { return "ML-102"; }
  const char* title() const override { return "Cement Plant"; }
  const char* help() const override {
    return "Don't let any hopper overflow.\nL1/L2/R1/R2 = go to a hopper,\npress again = open the valve.";
  }
  void reset() override {
    baseA = 560; baseB = 440; minP = 220; speedK = 2;
    memset(lv, 0, sizeof(lv)); memset(belt, 0, sizeof(belt));
    pp = 0; spill = -1; truck[0] = truck[1] = 0;
  }
  void press(uint8_t b) override {
    int c = quad(b);
    if (pp != c) { pp = c; snd::click(); return; }
    if (lv[c] == 0) { snd::click(); return; }
    lv[c]--;
    if (!(c & 1)) {
      int d = c + 1;
      addScore(1);
      if (++lv[d] > 3) { spill = d; miss(); }
    } else {
      truck[c >= 2 ? 1 : 0] = 3;
      addScore(2);
    }
  }
  void step() override {
    if (truck[0]) truck[0]--;
    if (truck[1]) truck[1]--;
    int p = 8 + score / 12 + (modeB ? 5 : 0);
    if (p > 30) p = 30;
    for (int s = 0; s < 2; s++) {
      if (belt[s][2]) {
        belt[s][2] = false;
        int h = s == 0 ? 0 : 2;
        if (++lv[h] > 3) { spill = h; miss(); return; }
      }
      for (int k = 2; k > 0; k--) belt[s][k] = belt[s][k - 1];
      belt[s][0] = !belt[s][1] && rnd(100) < p;
    }
  }
  void afterMiss() override { if (spill >= 0) lv[spill] = 1; spill = -1; }
  void draw(LCD& l) override {
    l.Drect(0, 66, 112, 4); l.Drect(368, 66, 112, 4);
    l.Drect(186, 159, 108, 3); l.Drect(0, 317, 480, 3);
    l.Dline(240, 60, 240, 316, 1.5f);
    for (int s = 0; s < 2; s++)
      for (int k = 0; k < 3; k++) {
        int x = s == 0 ? 20 + k * 35 : 460 - k * 35;
        l.rrect(x - 12, 50, 24, 14, 4, belt[s][k]);
      }
    for (int c = 0; c < 4; c++) {
      int x = HX(c), y = HY(c);
      l.Dbox(x, y, 60, 60, 3);
      for (int i = 0; i < 3; i++) l.rect(x + 7, y + 60 - 7 - (i + 1) * 16 + 4, 46, 12, lv[c] > i);
      l.rect(x + 24, y + 60, 12, 8, pp == c);
      l.tri(x - 12, y, x + 72, y, x + 30, y - 14, spill == c);
      l.person(PXp(c), PY(c), pp == c, 2, c >= 2 ? 1 : -1);
    }
    for (int t = 0; t < 2; t++) {
      int x = t == 0 ? 110 : 290;
      l.Dbox(x, 276, 80, 30, 3);
      l.Dcirc(x + 16, 310, 7); l.Dcirc(x + 64, 310, 7);
      l.rrect(x + 10, 264, 60, 14, 6, truck[t] > 0);
    }
  }
};

// =====================================================================
//  OC-22  OCTOPUS - grab the treasure, avoid the tentacles
// =====================================================================
class Octopus : public Game {
  int8_t pos = 0, len[4], dir[4], caught = -1;
  bool bag = false;
  static int ML(int i) { static const int8_t m[4] = {3, 4, 4, 3}; return m[i]; }
  static int DX(int p) { static const int16_t x[6] = {56, 136, 206, 276, 346, 428}; return x[p]; }
  static int DY(int p) { return p == 0 ? 116 : 306; }
  static void tp(int i, int j, int& x, int& y) {
    int n = ML(i);
    x = lerpi(200 + i * 27, DX(i + 1), j + 1, n);
    y = lerpi(186, 252, j + 1, n);
  }
  void check() {
    if (pos >= 1 && pos <= 4 && len[pos - 1] == ML(pos - 1)) { caught = pos - 1; miss(); }
  }
  void moveT() {
    int i = rnd(4);
    len[i] += dir[i];
    if (len[i] >= ML(i)) { len[i] = ML(i); dir[i] = -1; }
    else if (len[i] <= 0) { len[i] = 0; dir[i] = 1; }
    else if (rnd(100) < 20) dir[i] = -dir[i];
  }
public:
  const char* code() const override { return "OC-22"; }
  const char* title() const override { return "Octopus"; }
  const char* help() const override {
    return "Dive for treasure, return to the boat.\nL - towards boat, R - towards chest.\nR at chest = 1 pt, return = 3 pts.";
  }
  void reset() override {
    baseA = 330; baseB = 260; minP = 120; speedK = 1;
    pos = 0; bag = false; caught = -1;
    for (int i = 0; i < 4; i++) { len[i] = 0; dir[i] = 1; }
  }
  void press(uint8_t b) override {
    if (isLeft(b)) {
      if (pos > 0) {
        pos--;
        if (pos == 0 && bag) { addScore(3); bag = false; } else snd::click();
      }
    } else {
      if (pos < 5) { pos++; snd::click(); }
      else { addScore(1); bag = true; }
    }
    check();
  }
  void step() override {
    moveT();
    if (modeB || score >= 120) moveT();
    check();
  }
  void afterMiss() override {
    pos = 0; bag = false; caught = -1;
    for (int i = 0; i < 4; i++) { len[i] = 0; dir[i] = 1; }
  }
  void draw(LCD& l) override {
    l.Drect(0, 118, 480, 2);
    l.Drect(12, 116, 92, 10); l.Dtri(104, 116, 104, 126, 116, 116);
    l.Drect(100, 310, 380, 3);
    l.Dbox(404, 280, 56, 28, 3); l.Drect(404, 270, 56, 6);
    l.Dell(252, 160, 64, 30);
    for (int i = 0; i < 4; i++)
      for (int j = 0; j < ML(i); j++) {
        int x, y; tp(i, j, x, y);
        l.circ(x, y, j == ML(i) - 1 ? 10 : 8, len[i] > j);
      }
    for (int p = 0; p < 6; p++) {
      bool on = pos == p;
      int x = DX(p), y = DY(p);
      l.person(x, y, on, 2);
      l.ring(x, y - 44, 11, 3, on);
      l.circ(x + 22, y - 24, 7, on && bag);
    }
  }
};

// =====================================================================
//  PR-21  PARACHUTE - catch the jumpers with the boat
// =====================================================================
class Parachute : public Game {
  bool pa[3][7];
  int8_t boat = 1, lost = -1;
  static int L(int ln) { return 7 - ln; }
  static int BX(int p) { return 130 + p * 110; }
  static void ppt(int ln, int k, int& x, int& y) {
    int n = L(ln) - 1;
    int sx = 392 + ln * 14, sy = 86 + ln * 18, ex = BX(ln), ey = 226;
    x = lerpi(sx, ex, k, n);
    y = lerpi(sy, ey, k, n);
    if (k > 0 && k < n) x += (k & 1) ? 10 : -10;
  }
public:
  const char* code() const override { return "PR-21"; }
  const char* title() const override { return "Parachute"; }
  const char* help() const override {
    return "Catch the parachutists in your boat.\nL1/L2 - left,  R1/R2 - right.\nBeware of the sharks!";
  }
  void reset() override {
    baseA = 560; baseB = 420; minP = 190; speedK = 3;
    memset(pa, 0, sizeof(pa));
    boat = 1; lost = -1;
  }
  void press(uint8_t b) override {
    if (isLeft(b) && boat > 0) boat--;
    else if (isRight(b) && boat < 2) boat++;
    snd::click();
  }
  void step() override {
    for (int ln = 0; ln < 3; ln++) {
      int e = L(ln) - 1;
      if (pa[ln][e]) {
        pa[ln][e] = false;
        if (boat == ln) addScore(1);
        else { lost = ln; miss(); return; }
      }
      for (int k = e; k > 0; k--) pa[ln][k] = pa[ln][k - 1];
      pa[ln][0] = false;
    }
    bool busy[9] = {false};
    int cnt = 0;
    for (int ln = 0; ln < 3; ln++)
      for (int k = 0; k < L(ln); k++)
        if (pa[ln][k]) { cnt++; busy[L(ln) - k] = true; }
    int target = 1 + score / 20 + (modeB ? 1 : 0);
    if (target > 5) target = 5;
    if (cnt < target && rnd(100) < 55) {
      int ln = rnd(3);
      if (!busy[L(ln)] && !pa[ln][1]) pa[ln][0] = true;
    }
  }
  void afterMiss() override { lost = -1; }
  void draw(LCD& l) override {
    l.Dell(420, 66, 32, 13); l.Drect(372, 50, 96, 3); l.Drect(418, 50, 4, 6);
    l.Drect(446, 62, 34, 4);
    l.Drect(0, 284, 480, 3);
    for (int ln = 0; ln < 3; ln++)
      for (int k = 0; k < L(ln); k++) {
        int x, y; ppt(ln, k, x, y);
        bool on = pa[ln][k];
        l.arc(x, y - 6, 0, 14, 180, 360, on);
        l.line(x - 12, y - 6, x - 3, y + 6, on, 1);
        l.line(x + 12, y - 6, x + 3, y + 6, on, 1);
        l.mini(x, y + 28, on);
      }
    for (int p = 0; p < 3; p++) {
      bool on = boat == p;
      int x = BX(p);
      l.rect(x - 32, 264, 64, 10, on);
      l.tri(x - 42, 264, x - 32, 264, x - 32, 274, on);
      l.tri(x + 32, 264, x + 42, 264, x + 32, 274, on);
      l.mini(x, 264, on);
      l.tri(x + 28, 304, x + 52, 304, x + 44, 288, lost == p);
      l.circ(x + 10, 298, 5, lost == p);
    }
  }
};

// =====================================================================
//  PG-23  DECK - catch bottles, avoid anchors
// =====================================================================
class Deck : public Game {
  int8_t it[3][5];   // 0 none, 1 bottle, 2 anchor
  int8_t pos = 1, thr = 1, broke = -1, hit = -1;
  static int CX(int c) { return 140 + c * 100; }
  static int IY(int k) { return 100 + k * 34; }
public:
  const char* code() const override { return "PG-23"; }
  const char* title() const override { return "Deck"; }
  const char* help() const override {
    return "Catch bottles, but NOT anchors!\nL1/L2 - left,  R1/R2 - right.\nAnchors may fall past you.";
  }
  void reset() override {
    baseA = 560; baseB = 440; minP = 190; speedK = 3;
    memset(it, 0, sizeof(it));
    pos = 1; thr = 1; broke = hit = -1;
  }
  void press(uint8_t b) override {
    if (isLeft(b) && pos > 0) pos--;
    else if (isRight(b) && pos < 2) pos++;
    snd::click();
  }
  void step() override {
    for (int c = 0; c < 3; c++) {
      int t = it[c][4];
      if (t) {
        it[c][4] = 0;
        if (pos == c) {
          if (t == 1) addScore(1);
          else { hit = c; miss(); return; }
        } else if (t == 1) { broke = c; miss(); return; }
      }
      for (int k = 4; k > 0; k--) it[c][k] = it[c][k - 1];
      it[c][0] = 0;
    }
    int p = 35 + score / 8;
    if (p > 70) p = 70;
    if (rnd(100) < p) {
      int c = rnd(3);
      it[c][0] = rnd(100) < (modeB ? 25 : 15) ? 2 : 1;
      thr = c;
    }
  }
  void afterMiss() override { memset(it, 0, sizeof(it)); hit = broke = -1; }
  void draw(LCD& l) override {
    l.Drect(70, 80, 340, 4);
    l.Drect(0, 300, 480, 4);
    l.Dtri(0, 304, 40, 304, 40, 320); l.Dtri(440, 304, 480, 304, 440, 320); l.Drect(40, 304, 400, 16);
    for (int c = 0; c < 3; c++) {
      l.mini(CX(c), 78, thr == c);
      for (int k = 0; k < 5; k++) {
        int x = CX(c), y = IY(k);
        bool bo = it[c][k] == 1, an = it[c][k] == 2;
        l.rrect(x - 6, y - 10, 12, 20, 3, bo); l.rect(x - 2, y - 16, 4, 6, bo);
        l.ring(x + 22, y - 10, 5, 2, an); l.line(x + 22, y - 5, x + 22, y + 10, an, 1.5f);
        l.arc(x + 22, y + 2, 8, 11, 0, 180, an);
      }
      bool on = pos == c;
      l.person(CX(c), 298, on, 1);
      l.circ(CX(c) - 12, 240, 4, hit == c); l.circ(CX(c) + 12, 236, 4, hit == c);
      l.tri(CX(c) + 26, 298, CX(c) + 34, 284, CX(c) + 40, 298, broke == c);
      l.tri(CX(c) + 38, 298, CX(c) + 46, 288, CX(c) + 52, 298, broke == c);
    }
  }
};

// =====================================================================
//  SP-30  TENNIS - return balls at 3 heights
// =====================================================================
class Tennis : public Game {
  struct B { int8_t row, k, dir; bool act; };
  B b[3];
  int8_t prow = 1, mrow = -1, orow = 1;
  static int RY(int r) { return 116 + r * 72; }
  static int BXk(int k) { return 384 - k * 46; }
public:
  const char* code() const override { return "SP-30"; }
  const char* title() const override { return "Tennis"; }
  const char* help() const override {
    return "Return the balls with your racket.\nL1/R1 - up,  L2/R2 - down.\nGame B: balls change lanes.";
  }
  void reset() override {
    baseA = 520; baseB = 420; minP = 180; speedK = 3;
    for (int i = 0; i < 3; i++) b[i].act = false;
    prow = 1; mrow = -1; orow = 1;
  }
  void press(uint8_t bt) override {
    if (isUp(bt) && prow > 0) prow--;
    else if (!isUp(bt) && prow < 2) prow++;
    snd::click();
  }
  void step() override {
    for (int i = 0; i < 3; i++) {
      if (!b[i].act) continue;
      if (b[i].dir > 0) {
        b[i].k++;
        if (modeB && b[i].k == 3 && rnd(100) < 30) {
          int r = b[i].row + (rnd(2) ? 1 : -1);
          if (r >= 0 && r < 3) b[i].row = r;
        }
        if (b[i].k >= 6) {
          if (prow == b[i].row) { b[i].dir = -1; addScore(1); }
          else { mrow = b[i].row; b[i].act = false; miss(); return; }
        }
      } else if (--b[i].k < 0) b[i].act = false;
    }
    int inc = 0;
    for (int i = 0; i < 3; i++) if (b[i].act && b[i].dir > 0) inc++;
    int target = 1 + score / 40 + (modeB ? 1 : 0);
    if (target > 3) target = 3;
    if (inc < target && rnd(100) < 45)
      for (int i = 0; i < 3; i++)
        if (!b[i].act) { b[i] = B{(int8_t)rnd(3), 0, 1, true}; orow = b[i].row; break; }
  }
  void afterMiss() override { mrow = -1; }
  void draw(LCD& l) override {
    l.Drect(40, 317, 400, 3);
    l.Drect(238, 250, 4, 67);
    for (int r = 0; r < 3; r++) {
      for (int k = 0; k <= 6; k++) {
        bool on = false;
        for (int i = 0; i < 3; i++) if (b[i].act && b[i].row == r && b[i].k == k) on = true;
        l.circ(BXk(k), RY(r), 7, on);
      }
      l.person(64, RY(r) + 40, prow == r, 2);
      l.ring(96, RY(r) + 2, 12, 3, prow == r);
      l.person(430, RY(r) + 40, orow == r, 2, -1);
      l.circ(26, RY(r), 7, mrow == r);
    }
  }
};

// =====================================================================
//  YM-105  JUMPER - jump over gaps and obstacles
// =====================================================================
class Runner : public Game {
  int8_t ter[10];      // 0 ground, 1 gap, 2 block, 3 coin
  int8_t air = 0, cool = 0;
  static int X(int i) { return 24 + i * 48; }
  static const int GY = 288;
public:
  const char* code() const override { return "YM-105"; }
  const char* title() const override { return "Jumper"; }
  const char* help() const override {
    return "Jump over gaps and blocks.\nAny side button = jump.\nCoin in the air = 5 points.";
  }
  void reset() override {
    baseA = 430; baseB = 340; minP = 170; speedK = 2;
    memset(ter, 0, sizeof(ter));
    air = 0; cool = 3;
  }
  void press(uint8_t) override { if (air == 0) { air = 2; snd::click(); } }
  void step() override {
    for (int i = 0; i < 9; i++) ter[i] = ter[i + 1];
    if (cool > 0) { cool--; ter[9] = rnd(100) < 15 ? 3 : 0; }
    else {
      int r = rnd(100), ch = 22 + score / 8 + (modeB ? 10 : 0);
      if (ch > 50) ch = 50;
      if (r < ch) { ter[9] = rnd(2) ? 1 : 2; cool = 2; }
      else if (r < ch + 12) ter[9] = 3;
      else ter[9] = 0;
    }
    int t = ter[2];
    if (air > 0) {
      if (t == 1 || t == 2) addScore(1);
      else if (t == 3) { addScore(5); ter[2] = 0; }
      air--;
    } else if (t == 1 || t == 2) { miss(); return; }
  }
  void afterMiss() override { for (int i = 0; i < 6; i++) ter[i] = 0; air = 0; cool = 2; }
  void draw(LCD& l) override {
    l.Dell(90, 90, 36, 12); l.Dell(300, 76, 46, 14); l.Dell(420, 110, 30, 10);
    l.Darc(380, 316, 50, 54, 180, 360);
    for (int i = 0; i < 10; i++) {
      l.rect(X(i) - 24, GY, 48, 10, ter[i] != 1);
      l.rect(X(i) - 14, GY - 28, 28, 28, ter[i] == 2);
      l.circ(X(i), GY - 104, 9, ter[i] == 3);
    }
    l.person(X(2), GY, air == 0 && !freeze, 2);
    l.person(X(2), GY - 66, air > 0, 1);
    l.line(X(2) - 12, GY - 10, X(2) + 12, GY + 6, freeze, 3);
  }
};

// =====================================================================
//  TF-104  FISH - catch jumping fish and carry them to the tank
// =====================================================================
class Fish : public Game {
  bool f[3][7];
  int8_t pos = 0, load = 0, spill = -1;
  static int LEN(int c) { return 4 + c; }
  static int LX(int c) { return 170 + c * 76; }
  static int PX(int p) { return p < 3 ? LX(p) : 392; }
  static void fp(int c, int k, int& x, int& y) {
    int n = LEN(c), t = k + 1;
    x = lerpi(86, LX(c), t, n);
    y = lerpi(168, 250, t, n) - (int)lroundf(110 * sinf(PI_F * t / n));
  }
public:
  const char* code() const override { return "TF-104"; }
  const char* title() const override { return "Fish"; }
  const char* help() const override {
    return "Catch fish in the bucket (max 5) and\nempty it into the right tank (2 pts each).\nL1/L2 - left,  R1/R2 - right.";
  }
  void reset() override {
    baseA = 560; baseB = 440; minP = 200; speedK = 3;
    memset(f, 0, sizeof(f));
    pos = 0; load = 0; spill = -1;
  }
  void press(uint8_t b) override {
    if (isLeft(b) && pos > 0) pos--;
    else if (isRight(b) && pos < 3) pos++;
    if (pos == 3 && load > 0) { addScore(load * 2); load = 0; }
    else snd::click();
  }
  void step() override {
    for (int c = 0; c < 3; c++) {
      int e = LEN(c) - 1;
      if (f[c][e]) {
        f[c][e] = false;
        if (pos == c && load < 5) { load++; addScore(1); }
        else { spill = c; miss(); return; }
      }
      for (int k = e; k > 0; k--) f[c][k] = f[c][k - 1];
      f[c][0] = false;
    }
    bool busy[8] = {false};
    int cnt = 0;
    for (int c = 0; c < 3; c++)
      for (int k = 0; k < LEN(c); k++) if (f[c][k]) { cnt++; busy[LEN(c) - k] = true; }
    int target = 1 + score / 40 + (modeB ? 1 : 0);
    if (target > 3) target = 3;
    if (cnt < target && rnd(100) < 40) {
      int c = rnd(3);
      if (!busy[LEN(c)] && !f[c][1]) f[c][0] = true;
    }
  }
  void afterMiss() override { memset(f, 0, sizeof(f)); spill = -1; }
  void draw(LCD& l) override {
    l.Dbox(8, 160, 76, 156, 3); l.Drect(11, 182, 70, 2);
    l.Dbox(412, 196, 64, 120, 3); l.Drect(415, 218, 58, 2);
    l.Drect(84, 317, 328, 3);
    for (int c = 0; c < 3; c++)
      for (int k = 0; k < LEN(c); k++) {
        int x, y; fp(c, k, x, y);
        bool on = f[c][k];
        l.ell(x, y, 10, 6, on);
        l.tri(x - 8, y, x - 17, y - 6, x - 17, y + 6, on);
      }
    for (int p = 0; p < 4; p++) {
      bool on = pos == p;
      int x = PX(p);
      l.person(x - 28, 314, on, 2, 1);
      l.rrect(x - 15, 262, 30, 22, 4, on);
    }
    for (int c = 0; c < 3; c++) l.ell(LX(c) + 24, 306, 10, 5, spill == c);
    for (int i = 0; i < 5; i++) {
      int x = 410 + (i % 3) * 22 + (i / 3) * 11, y0 = i < 3 ? 172 : 184;
      l.ell(x, y0, 7, 4, load > i);
      l.tri(x - 6, y0, x - 11, y0 - 4, x - 11, y0 + 4, load > i);
    }
  }
};

// =====================================================================
//  TL-28  TURTLE BRIDGE - carry parcels across turtle backs
// =====================================================================
class Turtle : public Game {
  int8_t st[5], tm[5];  // 0 surfaced, 1 warning, 2 diving
  int8_t pos = 0, fell = -1;
  bool carry = true;
  static int X(int p) { return p == 0 ? 40 : p == 6 ? 446 : 110 + (p - 1) * 70; }
  static const int WY = 252;
public:
  const char* code() const override { return "TL-28"; }
  const char* title() const override { return "Turtle Bridge"; }
  const char* help() const override {
    return "Carry the parcel to the other shore.\nL - left,  R - right.\nCareful: turtles dive!";
  }
  void reset() override {
    baseA = 520; baseB = 420; minP = 200; speedK = 2;
    for (int i = 0; i < 5; i++) { st[i] = 0; tm[i] = 0; }
    pos = 0; fell = -1; carry = true;
  }
  void press(uint8_t b) override {
    int np = pos + (isLeft(b) ? -1 : 1);
    if (np < 0 || np > 6) return;
    bool fwd = np > pos;
    pos = np;
    if (pos >= 1 && pos <= 5 && st[pos - 1] == 2) { fell = pos - 1; miss(); return; }
    if (pos == 6 && carry) { carry = false; addScore(5); return; }
    if (pos == 0 && !carry) { carry = true; snd::click(); return; }
    if (carry && fwd) addScore(1); else snd::click();
  }
  void step() override {
    int diving = 0;
    for (int i = 0; i < 5; i++) if (st[i] > 0) diving++;
    int p = 6 + score / 12 + (modeB ? 6 : 0);
    if (p > 30) p = 30;
    int maxD = 1 + (score >= 100 ? 1 : 0) + (modeB ? 1 : 0);
    for (int i = 0; i < 5; i++) {
      if (st[i] == 2) { if (--tm[i] <= 0) st[i] = 0; }
      else if (st[i] == 1) {
        st[i] = 2; tm[i] = 2 + rnd(2);
        if (pos == i + 1) { fell = i; miss(); return; }
      } else if (diving < maxD && rnd(100) < p) { st[i] = 1; diving++; }
    }
  }
  void afterMiss() override {
    pos = 0; carry = true; fell = -1;
    for (int i = 0; i < 5; i++) st[i] = 0;
  }
  void draw(LCD& l) override {
    l.Drect(0, 232, 74, 88); l.Drect(412, 232, 68, 88);
    l.Drect(74, WY, 338, 3);
    l.Dline(100, 290, 130, 290); l.Dline(220, 280, 250, 280); l.Dline(330, 296, 360, 296);
    for (int i = 0; i < 5; i++) {
      int x = X(i + 1);
      l.arc(x, WY, 0, 28, 180, 360, st[i] < 2);
      l.circ(x + 33, WY - 12, 7, st[i] == 0);
      l.circ(x + 33, WY + 4, 7, st[i] == 1);
      l.circ(x, WY + 22, 6, fell == i); l.circ(x - 14, WY + 14, 4, fell == i); l.circ(x + 14, WY + 14, 4, fell == i);
    }
    for (int p = 0; p < 7; p++) {
      int y = (p == 0 || p == 6) ? 232 : WY - 28;
      bool on = pos == p;
      l.person(X(p), y, on, 1);
      l.rect(X(p) - 10, y - 66, 20, 14, on && carry);
    }
  }
};

// =====================================================================
//  GX-16  GALAXY RAID - space shooter: shoot down the alien fleet
// =====================================================================
class Galaxy : public Game {
  static const int NE = 24, NB = 3, NEB = 8;
  struct En { float x, y, vx; uint8_t st; int8_t r, c; };   // st: 0 dead, 1 formation, 2 diving, 3 returning
  struct Bul { float x, y; bool act; };
  En en[NE];
  Bul pb[NB], eb[NEB];
  float px = 240, sway = 0;
  int fireCd = 0, diveCd = 40, wave = 1, touchX = -1;
  bool hitShip = false;
  float homeX(const En& e) const { return 86 + e.c * 44 + 26 * sinf(sway); }
  float homeY(const En& e) const { return 80 + e.r * 32; }
  void clearBullets() { for (auto& b : pb) b.act = false; for (auto& b : eb) b.act = false; }
  void newWave() {
    for (int i = 0; i < NE; i++) {
      en[i].r = i / 8; en[i].c = i % 8; en[i].st = 1; en[i].vx = 0;
      en[i].x = homeX(en[i]); en[i].y = homeY(en[i]);
    }
    clearBullets();
    diveCd = 40;
  }
  void fire(const En& e) {
    for (auto& b : eb) if (!b.act) { b.x = e.x; b.y = e.y + 10; b.act = true; return; }
  }
public:
  const char* code() const override { return "GX-16"; }
  const char* title() const override { return "Galaxy Raid"; }
  const char* help() const override {
    return "Shoot down the alien fleet!\nL1/L2 - left,  R1/R2 - right (hold).\nAuto-fire. Touch: drag the ship.";
  }
  void reset() override { wave = 1; px = 240; fireCd = 0; hitShip = false; touchX = -1; sway = 0; newWave(); }
  uint16_t period() const override { int p = (modeB ? 38 : 46) - wave; return p < 28 ? 28 : p; }
  bool quietSteps() const override { return true; }
  bool wantsTouch() const override { return true; }
  void touch(int x, int, bool down) override { touchX = down ? x : -1; }
  void press(uint8_t) override {}
  void step() override {
    sway += 0.05f;
    const float sp = 7;
    if (input::down(B_L1) || input::down(B_L2)) px -= sp;
    if (input::down(B_R1) || input::down(B_R2)) px += sp;
    if (touchX >= 0) { float d = touchX - px; if (d > sp) d = sp; if (d < -sp) d = -sp; px += d; }
    if (px < 24) px = 24;
    if (px > 456) px = 456;
    if (--fireCd <= 0)
      for (auto& b : pb) if (!b.act) { b.x = px; b.y = 272; b.act = true; fireCd = 7; snd::click(); break; }
    for (auto& b : pb) {
      if (!b.act) continue;
      b.y -= 11;
      if (b.y < 50) { b.act = false; continue; }
      for (auto& e : en)
        if (e.st && fabsf(b.x - e.x) < 15 && fabsf(b.y - e.y) < 12) {
          int pts = e.st == 2 ? 2 : 1;
          e.st = 0; b.act = false; addScore(pts);
          break;
        }
    }
    int alive = 0;
    for (auto& e : en) {
      if (!e.st) continue;
      alive++;
      if (e.st == 1) {
        e.x = homeX(e); e.y = homeY(e);
        if (rnd(1000) < 2 + wave) fire(e);
      } else if (e.st == 2) {
        float vy = 3.2f + wave * 0.3f;
        e.y += vy > 6 ? 6 : vy;
        e.vx += (px - e.x) * 0.004f;
        if (e.vx > 4) e.vx = 4;
        if (e.vx < -4) e.vx = -4;
        e.x += e.vx;
        if (e.y < 240 && rnd(100) < 4) fire(e);
        if (e.y > 330) { e.y = 30; e.st = 3; }
      } else {
        float dx = homeX(e) - e.x, dy = homeY(e) - e.y, d = sqrtf(dx * dx + dy * dy);
        if (d < 4) e.st = 1; else { e.x += dx / d * 4; e.y += dy / d * 4; }
      }
      if (e.st == 2 && fabsf(e.x - px) < 22 && fabsf(e.y - 286) < 16) { e.st = 0; hitShip = true; miss(); return; }
    }
    if (--diveCd <= 0) {
      int idx[NE], n = 0;
      for (int i = 0; i < NE; i++) if (en[i].st == 1) idx[n++] = i;
      if (n) { En& e = en[idx[rnd(n)]]; e.st = 2; e.vx = (px - e.x) * 0.01f; }
      int cd = 50 - wave * 4 - (modeB ? 10 : 0);
      diveCd = cd < 12 ? 12 : cd;
    }
    for (auto& b : eb) {
      if (!b.act) continue;
      b.y += 6;
      if (b.y > 320) { b.act = false; continue; }
      if (fabsf(b.x - px) < 14 && fabsf(b.y - 288) < 12) { b.act = false; hitShip = true; miss(); return; }
    }
    if (alive == 0) { wave++; addScore(5); newWave(); }
  }
  void afterMiss() override {
    hitShip = false; px = 240; clearBullets();
    for (auto& e : en) if (e.st == 2) { e.st = 3; e.y = 30; }
  }
  void draw(LCD& l) override {
    if (l.pass == P_DECOR) {
      for (int i = 0; i < 24; i++) l.Dcirc((i * 97 + 31) % 470 + 5, 56 + (i * 53) % 250, 1 + (i % 3 == 0));
      return;
    }
    if (l.pass != P_INK) return;
    if (!hitShip) {
      int x = (int)px;
      l.tri(x, 268, x - 14, 300, x + 14, 300, true);
      l.rect(x - 22, 288, 8, 14, true);
      l.rect(x + 14, 288, 8, 14, true);
    } else {
      l.ring((int)px, 288, 18, 3, true);
      l.circ((int)px, 288, 7, true);
    }
    for (auto& e : en) {
      if (!e.st) continue;
      int x = (int)e.x, y = (int)e.y;
      if (e.r == 0) {
        l.ell(x, y, 12, 8, true);
        l.line(x - 6, y - 7, x - 10, y - 13, true, 1.5f);
        l.line(x + 6, y - 7, x + 10, y - 13, true, 1.5f);
      } else {
        l.rrect(x - 11, y - 6, 22, 12, 4, true);
        l.line(x - 11, y + 2, x - 15, y + 9, true, 1.5f);
        l.line(x + 11, y + 2, x + 15, y + 9, true, 1.5f);
      }
    }
    for (auto& b : pb) if (b.act) l.rect((int)b.x - 2, (int)b.y - 7, 4, 12, true);
    for (auto& b : eb) if (b.act) l.circ((int)b.x, (int)b.y, 3, true);
    char w[12];
    snprintf(w, sizeof(w), "WAVE %d", wave);
    l.itext(w, 8, 312, DT_ML, &fonts::Font2);
  }
};

// =====================================================================
//  BR-17  BRICK BREAKER - bounce the ball with the paddle
// =====================================================================
class Bricks : public Game {
  static const int BC = 10, BRW = 5;
  bool br[BRW][BC];
  float bx = 240, by = 288, vx = 0, vy = 0, pxp = 240, speed = 4.2f;
  int hold = 0, level = 1, touchX = -1, left = 0;
  int pw() const { return modeB ? 56 : 76; }
  static int BX(int c) { return 24 + c * 44; }
  static int BY(int r) { return 66 + r * 20; }
  void build() {
    for (int r = 0; r < BRW; r++) for (int c = 0; c < BC; c++) br[r][c] = true;
    left = BRW * BC;
    speed = (modeB ? 5.0f : 4.2f) + (level - 1) * 0.5f;
    if (speed > 8) speed = 8;
  }
  void serve() { hold = 30; bx = pxp; by = 288; vx = vy = 0; }
  bool hitBrick() {
    for (int r = 0; r < BRW; r++)
      for (int c = 0; c < BC; c++)
        if (br[r][c] && bx + 5 > BX(c) && bx - 5 < BX(c) + 40 && by + 5 > BY(r) && by - 5 < BY(r) + 14) {
          br[r][c] = false; left--; addScore(BRW - r);
          return true;
        }
    return false;
  }
public:
  const char* code() const override { return "BR-17"; }
  const char* title() const override { return "Brick Breaker"; }
  const char* help() const override {
    return "Bounce the ball and break all bricks!\nL1/L2 - left,  R1/R2 - right (hold).\nTouch: drag the paddle.";
  }
  void reset() override { level = 1; pxp = 240; touchX = -1; build(); serve(); }
  uint16_t period() const override { return 28; }
  bool quietSteps() const override { return true; }
  bool wantsTouch() const override { return true; }
  void touch(int x, int, bool down) override { touchX = down ? x : -1; }
  void press(uint8_t) override {}
  void step() override {
    const float sp = 9;
    if (input::down(B_L1) || input::down(B_L2)) pxp -= sp;
    if (input::down(B_R1) || input::down(B_R2)) pxp += sp;
    if (touchX >= 0) { float d = touchX - pxp; if (d > 14) d = 14; if (d < -14) d = -14; pxp += d; }
    float half = pw() / 2.0f;
    if (pxp < half + 4) pxp = half + 4;
    if (pxp > 476 - half) pxp = 476 - half;
    if (hold > 0) {
      bx = pxp; by = 288;
      if (--hold == 0) {
        float a = (rnd(60) - 30) * PI_F / 180;
        vx = speed * sinf(a); vy = -speed * cosf(a);
      }
      return;
    }
    bx += vx;
    if (bx < 9) { bx = 9; vx = -vx; snd::click(); }
    if (bx > 471) { bx = 471; vx = -vx; snd::click(); }
    if (hitBrick()) vx = -vx;
    by += vy;
    if (by < 56) { by = 56; vy = -vy; snd::click(); }
    if (hitBrick()) vy = -vy;
    if (vy > 0 && by + 5 >= 296 && by + 5 <= 308 && fabsf(bx - pxp) <= half + 5) {
      float off = (bx - pxp) / half;
      if (off > 1) off = 1;
      if (off < -1) off = -1;
      if (fabsf(off) < 0.2f) off = (off < 0 || (off == 0 && vx < 0)) ? -0.2f : 0.2f;   // never bounce straight up
      vx = speed * 0.85f * off;
      float v2 = speed * speed - vx * vx;
      vy = -sqrtf(v2 < 1 ? 1 : v2);
      by = 290;
      snd::click();
    }
    if (by > 324) { miss(); return; }
    if (left == 0) { level++; addScore(10); build(); serve(); }
  }
  void afterMiss() override { serve(); }
  void draw(LCD& l) override {
    l.Drect(0, 50, 480, 3); l.Drect(0, 50, 4, 270); l.Drect(476, 50, 4, 270);
    for (int r = 0; r < BRW; r++)
      for (int c = 0; c < BC; c++) l.rect(BX(c), BY(r), 40, 14, br[r][c]);
    if (l.pass != P_INK) return;
    l.rrect((int)(pxp - pw() / 2.0f), 296, pw(), 9, 4, true);
    l.circ((int)bx, (int)by, 5, true);
    char t[12];
    snprintf(t, sizeof(t), "LEVEL %d", level);
    l.itext(t, 8, 312, DT_ML, &fonts::Font2);
  }
};

// =====================================================================
//  GAME LIST (menu order)
// =====================================================================
static Chef gFP24;
static Egg gEG26(false);
static Fire gFR27;
static Fort gID29;
static Manhole gMH06;
static Juggler gMB108;
static Cement gML102;
static Egg gMC25(true);
static Octopus gOC22;
static Parachute gPR21;
static Deck gPG23;
static Tennis gSP30;
static Runner gYM105;
static Fish gTF104;
static Turtle gTL28;
static Galaxy gGX16;
static Bricks gBR17;

Game* const GAMES[NUM_GAMES] = {&gFP24, &gEG26, &gFR27, &gID29, &gMH06, &gMB108, &gML102, &gMC25,
                                &gOC22, &gPR21, &gPG23, &gSP30, &gYM105, &gTF104, &gTL28, &gGX16, &gBR17};
