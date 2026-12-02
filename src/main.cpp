// =====================================================================
//  RETRO LCD 17in1  -  LCD game console on ESP32-S3 + ILI9488
// =====================================================================
#include "hw.h"
#include "lcd.h"
#include "game.h"
#include <Preferences.h>
#include "scores.h"

LGFX tft;
LGFX_Sprite canvas(&tft);
static LCD lcd;
static Preferences prefs;

enum State { ST_MENU, ST_MODE, ST_PLAY, ST_PAUSE, ST_OVER, ST_SETTINGS, ST_NAME, ST_SCORES };
static State st = ST_MENU;
static int sel = 0, scrollPx = 0, setSel = 0;
static bool selB = false, newRecord = false, blink = false, pwrArmed = false, confirmClear = false;
static Game* g = nullptr;
static uint32_t nextStep = 0, lastBlink = 0, lastDraw = 0, lastTouch = 0;
static bool dirty = true;
static uint16_t* prevBuf = nullptr;   // last frame sent to the display (for partial updates)
static bool forceFull = true;
static bool scoreSaved = false, scoresFromGame = false, newRankB = false;
static int newRank = -1, kSel = 27;
static char nameBuf[scores::NAME_LEN + 1];
static uint8_t brightness = 4;
static bool batLow = false, needCal = false;
static uint32_t lowSince = 0;

static const int ROWS = 8, ROW_H = 31, LIST_Y = 44;
static uint16_t C_BG, C_HEAD, C_SEL, C_TXT, C_CODE, C_DIM, C_PANEL, C_ACC;

static const uint8_t BRIGHT[5] = {40, 80, 130, 190, 255};

// ---------------------------------------------------------------------
static void loadSettings() {
  prefs.begin("retrolcd", false);
  brightness = prefs.getUChar("bright", 4);
  if (brightness > 4) brightness = 4;
  snd::setVolume(prefs.getUChar("vol", 2));
  scores::begin(&prefs);
#if USE_TOUCH
  uint16_t cal[8];
  if (prefs.getBytesLength("tcal") == sizeof(cal)) {
    prefs.getBytes("tcal", cal, sizeof(cal));
    tft.setTouchCalibrate(cal);
  } else {
    needCal = !prefs.getBool("tskip", false);   // first start: ask for calibration
  }
#endif
}

static void commitName();

static void goSleep() {
  if (st == ST_NAME) commitName();   // never lose a high score
  prefs.end();
  power::sleepNow();
}

// ---------------------------------------------------------------------
//  MENU DRAWING
// ---------------------------------------------------------------------
static void drawBattery(int x, int y) {
  int p = battery::percent();
  if (p < 0) return;
  uint16_t c = p < 15 ? (uint16_t)0xF800 : C_TXT;
  canvas.drawRect(x, y, 30, 14, c);
  canvas.fillRect(x + 30, y + 4, 3, 6, c);
  canvas.fillRect(x + 2, y + 2, 26 * p / 100, 10, c);
}

static const int BACK_W = 56;   // touch area of the "<" back button in the header

static void header(const char* t, bool back = false) {
  canvas.fillScreen(C_BG);
  canvas.fillRect(0, 0, 480, 38, C_HEAD);
  int tx = 12;
  if (back) {
    canvas.fillTriangle(16, 19, 30, 9, 30, 29, C_ACC);
    canvas.fillRect(30, 16, 12, 6, C_ACC);
    tx = BACK_W;
  }
  canvas.setFont(&fonts::FreeSansBold12pt7b);
  canvas.setTextDatum(DT_ML);
  canvas.setTextColor(C_TXT);
  canvas.drawString(t, tx, 19);
  drawBattery(438, 12);
  if (batLow) {
    canvas.setFont(&fonts::Font2);
    canvas.setTextDatum(DT_MR);
    canvas.setTextColor((uint16_t)0xF800);
    canvas.drawString("LOW BATTERY", 430, 19);
  }
}

static int maxScroll() { return NUM_GAMES * ROW_H - ROWS * ROW_H; }
static void clampScroll() { if (scrollPx < 0) scrollPx = 0; if (scrollPx > maxScroll()) scrollPx = maxScroll(); }
static void scrollToSel() {   // keep the selected row visible when using buttons
  if (sel * ROW_H < scrollPx) scrollPx = sel * ROW_H;
  if ((sel + 1) * ROW_H > scrollPx + ROWS * ROW_H) scrollPx = (sel + 1) * ROW_H - ROWS * ROW_H;
  clampScroll();
}

static void footer(const char* t) {
  canvas.setFont(&fonts::Font2);
  canvas.setTextDatum(DT_MC);
  canvas.setTextColor(C_DIM);
  canvas.drawString(t, 240, 308);
}

static void drawMenu() {
  header("RETRO LCD  17in1");
  canvas.setClipRect(0, LIST_Y, 480, ROWS * ROW_H);
  for (int i = 0; i < NUM_GAMES; i++) {
    int y = LIST_Y + i * ROW_H - scrollPx;
    if (y + ROW_H <= LIST_Y || y >= LIST_Y + ROWS * ROW_H) continue;
    if (i == sel) canvas.fillRoundRect(6, y, 466, ROW_H - 3, 6, C_SEL);
    canvas.setTextDatum(DT_ML);
    canvas.setFont(&fonts::FreeSansBold9pt7b);
    canvas.setTextColor(C_CODE);
    canvas.drawString(GAMES[i]->code(), 16, y + 14);
    canvas.setTextColor(C_TXT);
    canvas.drawString(GAMES[i]->title(), 104, y + 14);
    canvas.setFont(&fonts::Font2);
    canvas.setTextColor(C_DIM);
    canvas.setTextDatum(DT_MR);
    char buf[24];
    snprintf(buf, sizeof(buf), "A:%3u  B:%3u", scores::best(i, false), scores::best(i, true));
    canvas.drawString(buf, 462, y + 14);
  }
  canvas.clearClipRect();
  // scroll bar
  int h = ROWS * ROW_H * ROWS / NUM_GAMES;
  int y0 = LIST_Y + (ROWS * ROW_H - h) * scrollPx / maxScroll();
  canvas.fillRoundRect(475, y0, 4, h, 2, C_DIM);
  footer("Tap a game or drag the list  |  L/R + OK  |  MENU settings");
}

static void drawMode() {
  Game* gm = GAMES[sel];
  char t[40];
  snprintf(t, sizeof(t), "%s  %s", gm->code(), gm->title());
  header(t, true);
  // controls description
  canvas.setFont(&fonts::FreeSans9pt7b);
  canvas.setTextDatum(DT_TL);
  canvas.setTextColor(C_TXT);
  const char* p = gm->help();
  int y = 60;
  char line[64];
  while (*p) {
    int n = 0;
    while (*p && *p != '\n' && n < 63) line[n++] = *p++;
    line[n] = 0;
    if (*p == '\n') p++;
    canvas.drawString(line, 24, y);
    y += 28;
  }
  // A / B buttons
  for (int m = 0; m < 2; m++) {
    int x = m == 0 ? 50 : 260;
    bool s = selB == (m == 1);
    canvas.fillRoundRect(x, 170, 170, 80, 10, s ? C_ACC : C_PANEL);
    canvas.setFont(&fonts::FreeSansBold12pt7b);
    canvas.setTextDatum(DT_MC);
    canvas.setTextColor(s ? C_BG : C_TXT);
    canvas.drawString(m == 0 ? "GAME A" : "GAME B", x + 85, 196);
    canvas.setFont(&fonts::Font2);
    snprintf(t, sizeof(t), "best: %u", scores::best(sel, m == 1));
    canvas.drawString(t, x + 85, 230);
  }
  canvas.fillRoundRect(170, 260, 140, 30, 8, C_SEL);
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(DT_MC);
  canvas.setTextColor(C_TXT);
  canvas.drawString("TOP 10", 240, 275);
  footer("L1 game A  R1 game B  L2/R2 top 10  OK start  MENU back");
}

// ---------------------------------------------------------------------
//  HIGH SCORES: name entry (on-screen keyboard) and top-10 tables
// ---------------------------------------------------------------------
static const int KX = 30, KY = 150, KW = 60, KH = 40, NKEYS = 28;   // A..Z, DEL, OK
static void keyPos(int i, int& x, int& y) { x = KX + (i % 7) * KW; y = KY + (i / 7) * KH; }

static void drawName() {
  header("NEW HIGH SCORE!");
  char t[64];
  snprintf(t, sizeof(t), "%s  game %s  -  %u points  -  place %d", g->code(), selB ? "B" : "A", g->score,
           scores::rankFor(sel, selB, g->score) + 1);
  canvas.setFont(&fonts::FreeSans9pt7b);
  canvas.setTextDatum(DT_MC);
  canvas.setTextColor(C_CODE);
  canvas.drawString(t, 240, 58);
  canvas.fillRoundRect(120, 76, 240, 48, 8, C_PANEL);
  canvas.setFont(&fonts::FreeSansBold12pt7b);
  canvas.setTextColor(C_TXT);
  char shown[scores::NAME_LEN + 2];
  snprintf(shown, sizeof(shown), "%s%s", nameBuf, strlen(nameBuf) < (size_t)scores::NAME_LEN ? "_" : "");
  canvas.drawString(shown, 240, 101);
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(C_DIM);
  canvas.drawString("type your name:  L/R choose  |  OK type  |  MENU done", 240, 138);
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  for (int i = 0; i < NKEYS; i++) {
    int x, y;
    keyPos(i, x, y);
    bool s = i == kSel;
    canvas.fillRoundRect(x + 3, y + 3, KW - 6, KH - 6, 6, s ? C_ACC : C_HEAD);
    canvas.setTextColor(s ? C_BG : C_TXT);
    char lab[4] = {(char)('A' + i), 0, 0, 0};
    canvas.drawString(i < 26 ? lab : (i == 26 ? "DEL" : "OK"), x + KW / 2, y + KH / 2);
  }
}

static const int SC_BTN_Y = 286;
static void drawScores() {
  Game* gm = GAMES[sel];
  char t[48];
  snprintf(t, sizeof(t), "%s  %s", gm->code(), gm->title());
  header(t, true);
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.setTextDatum(DT_MC);
  for (int m = 0; m < 2; m++) {
    int x = m ? 245 : 125;
    bool s = selB == (m == 1);
    canvas.fillRoundRect(x, 44, 110, 24, 6, s ? C_ACC : C_PANEL);
    canvas.setTextColor(s ? C_BG : C_TXT);
    canvas.drawString(m ? "GAME B" : "GAME A", x + 55, 56);
  }
  const scores::Entry* e = scores::table(sel, selB);
  for (int i = 0; i < scores::N; i++) {
    int y = 74 + i * 21;
    if (scoresFromGame && i == newRank && selB == newRankB) canvas.fillRoundRect(60, y, 360, 20, 4, C_SEL);
    canvas.setFont(&fonts::FreeSansBold9pt7b);
    canvas.setTextColor(e[i].score ? C_TXT : C_DIM);
    char r[8];
    snprintf(r, sizeof(r), "%d.", i + 1);
    canvas.setTextDatum(DT_MR);
    canvas.drawString(r, 104, y + 10);
    canvas.setTextDatum(DT_ML);
    canvas.drawString(e[i].score ? e[i].name : "---", 120, y + 10);
    canvas.setTextDatum(DT_MR);
    snprintf(r, sizeof(r), "%u", e[i].score);
    if (e[i].score) { canvas.setTextColor(C_CODE); canvas.drawString(r, 400, y + 10); }
  }
  canvas.setTextDatum(DT_MC);
  canvas.fillRoundRect(110, SC_BTN_Y, 120, 28, 8, C_ACC);
  canvas.setTextColor(C_BG);
  canvas.drawString("PLAY", 170, SC_BTN_Y + 14);
  canvas.fillRoundRect(250, SC_BTN_Y, 120, 28, 8, C_SEL);
  canvas.setTextColor(C_TXT);
  canvas.drawString(scoresFromGame ? "MENU" : "BACK", 310, SC_BTN_Y + 14);
}

static void drawSettings() {
  header("SETTINGS", true);
  static const char* VOLN[4] = {"off", "quiet", "medium", "loud"};
  char items[5][40];
  snprintf(items[0], 40, "Sound: %s", VOLN[snd::volume()]);
  snprintf(items[1], 40, "Brightness: %d / 5", brightness + 1);
  snprintf(items[2], 40, "Touch calibration");
  snprintf(items[3], 40, confirmClear ? "Clear records - SURE? (OK)" : "Clear records");
  snprintf(items[4], 40, "Back");
  for (int i = 0; i < 5; i++) {
    int y = 56 + i * 44;
    if (i == setSel) canvas.fillRoundRect(20, y, 440, 38, 8, C_SEL);
    canvas.setFont(&fonts::FreeSansBold9pt7b);
    canvas.setTextDatum(DT_ML);
    canvas.setTextColor(i == 3 && confirmClear ? (uint16_t)0xFBE0 : C_TXT);
    canvas.drawString(items[i], 36, y + 19);
  }
  char b[40];
  if (battery::percent() >= 0) {
    snprintf(b, sizeof(b), "Battery: %u mV (%d%%)", battery::mv(), battery::percent());
    canvas.setFont(&fonts::Font2);
    canvas.setTextDatum(DT_MC);
    canvas.setTextColor(C_DIM);
    canvas.drawString(b, 240, 284);
  }
  footer("L1/R1 up  L2/R2 down  OK change  MENU back");
}

// ---------------------------------------------------------------------
//  GAME DRAWING
// ---------------------------------------------------------------------
static void drawHud() {
  for (int i = 0; i < 3; i++) {
    bool on = i < g->misses;
    if (g->freeze && !blink && i == g->misses - 1) on = false;
    int x = 22 + i * 32, y = 22;
    lcd.ring(x, y, 12, 3, on);
    lcd.line(x - 6, y - 6, x + 6, y + 6, on, 2);
    lcd.line(x - 6, y + 6, x + 6, y - 6, on, 2);
  }
  lcd.itext(g->modeB ? "GAME B" : "GAME A", 124, 22, DT_ML, &fonts::Font2);
  char t[40];
  snprintf(t, sizeof(t), "%s %s", g->code(), g->title());
  if (batLow) lcd.itext("LOW BATTERY - charge me!", 270, 22, DT_MC, &fonts::Font2, (millis() / 500) % 2);
  else lcd.Dtext(t, 270, 22, DT_MC, &fonts::Font2);
  lcd.number(392, 5, g->score, 3, 22, 34, 5);
}

// overlay with two buttons (also touch targets): left = OK action, right = MENU
static const int OV_Y = 180, OV_H = 34, OV_L = 110, OV_R = 250, OV_W = 120;
static void overlay(const char* t1, const char* t2, const char* okLabel) {
  canvas.fillRoundRect(90, 96, 300, 134, 12, C_PANEL);
  canvas.drawRoundRect(90, 96, 300, 134, 12, C_ACC);
  canvas.setTextDatum(DT_MC);
  canvas.setFont(&fonts::FreeSansBold12pt7b);
  canvas.setTextColor(C_TXT);
  canvas.drawString(t1, 240, 122);
  canvas.setFont(&fonts::FreeSans9pt7b);
  if (t2) { canvas.setTextColor(C_CODE); canvas.drawString(t2, 240, 154); }
  canvas.setFont(&fonts::FreeSansBold9pt7b);
  canvas.fillRoundRect(OV_L, OV_Y, OV_W, OV_H, 8, C_ACC);
  canvas.setTextColor(C_BG);
  canvas.drawString(okLabel, OV_L + OV_W / 2, OV_Y + OV_H / 2);
  canvas.fillRoundRect(OV_R, OV_Y, OV_W, OV_H, 8, C_SEL);
  canvas.setTextColor(C_TXT);
  canvas.drawString("MENU", OV_R + OV_W / 2, OV_Y + OV_H / 2);
}

static void drawGame() {
  canvas.fillScreen(lcd.bg);
  for (uint8_t p = 0; p < 3; p++) {
    lcd.pass = p;
    g->draw(lcd);
    drawHud();
  }
  if (st == ST_PAUSE) overlay("PAUSED", nullptr, "OK: resume");
  if (st == ST_OVER) {
    char t[40];
    snprintf(t, sizeof(t), newRecord ? "Score: %u  NEW RECORD!" : "Score: %u", g->score);
    overlay("GAME OVER", t, "OK: again");
  }
}

// Sends only the parts of the frame that changed since the last one.
// A full 480x320 frame takes ~90 ms over SPI; a moving ball needs ~1 ms.
static void pushFrame() {
  uint16_t* cur = (uint16_t*)canvas.getBuffer();
  if (!prevBuf || forceFull) {
    canvas.pushSprite(0, 0);
    tft.waitDMA();
    if (prevBuf) memcpy(prevBuf, cur, 480 * 320 * 2);
    forceFull = false;
    return;
  }
  const int BAND = 16;
  for (int b = 0; b < 320; b += BAND) {
    int x0 = 480, x1 = -1;
    for (int y = b; y < b + BAND; y++) {
      const uint32_t* c = (const uint32_t*)(cur + y * 480);
      const uint32_t* p = (const uint32_t*)(prevBuf + y * 480);
      int i = 0;
      while (i < 240 && c[i] == p[i]) i++;
      if (i == 240) continue;
      int j = 239;
      while (c[j] == p[j]) j--;
      if (i * 2 < x0) x0 = i * 2;
      if (j * 2 + 1 > x1) x1 = j * 2 + 1;
    }
    if (x1 < 0) continue;
    tft.setClipRect(x0, b, x1 - x0 + 1, BAND);
    canvas.pushSprite(0, 0);
    tft.waitDMA();
    for (int y = b; y < b + BAND; y++) memcpy(prevBuf + y * 480 + x0, cur + y * 480 + x0, (x1 - x0 + 1) * 2);
  }
  tft.clearClipRect();
}

static void render() {
  switch (st) {
    case ST_MENU: drawMenu(); break;
    case ST_MODE: drawMode(); break;
    case ST_NAME: drawName(); break;
    case ST_SCORES: drawScores(); break;
    case ST_SETTINGS: drawSettings(); break;
    default: drawGame(); break;
  }
  pushFrame();
}

// ---------------------------------------------------------------------
//  STATE LOGIC
// ---------------------------------------------------------------------
static void startGame() {
  g = GAMES[sel];
  g->begin(selB);
  newRecord = false;
  scoreSaved = false;
  newRank = -1;
  st = ST_PLAY;
  snd::start();
  nextStep = millis() + 900;
  dirty = true;
}

// Records the score once per game. ask=true (normal game over): a score that
// makes the top 10 opens the name entry; otherwise the last used name is taken.
static void endGame(bool ask = false) {
  if (!g || scoreSaved) return;
  scoreSaved = true;
  int r = scores::rankFor(sel, selB, g->score);
  newRecord = (r == 0);
  if (r < 0) return;
  if (ask) {
    memset(nameBuf, 0, sizeof(nameBuf));
    strncpy(nameBuf, scores::lastName(), scores::NAME_LEN);
    kSel = NKEYS - 1;   // "OK" pre-selected: one press keeps the last name
    st = ST_NAME;
  } else {
    newRank = scores::insert(sel, selB, g->score, scores::lastName());
    newRankB = selB;
  }
}

static void commitName() {
  if (!nameBuf[0]) strcpy(nameBuf, "???");
  scores::setLastName(nameBuf);
  newRank = scores::insert(sel, selB, g->score, nameBuf);
  newRankB = selB;
  scoresFromGame = true;
  st = ST_SCORES;
  dirty = true;
}

static void keyPress(int i) {
  size_t n = strlen(nameBuf);
  if (i < 26) { if (n < (size_t)scores::NAME_LEN) { nameBuf[n] = 'A' + i; nameBuf[n + 1] = 0; } }
  else if (i == 26) { if (n) nameBuf[n - 1] = 0; }
  else { commitName(); return; }
  snd::click();
  dirty = true;
}

static void openScores() { scoresFromGame = false; newRank = -1; st = ST_SCORES; snd::click(); dirty = true; }
static void leaveScores() { st = scoresFromGame ? ST_MENU : ST_MODE; scoresFromGame = false; snd::click(); dirty = true; }

static void calibrateTouch() {
#if USE_TOUCH
  uint16_t cal[8];
  tft.fillScreen(TFT_BLACK);
  tft.setFont(&fonts::FreeSans9pt7b);
  tft.setTextDatum(DT_MC);
  tft.setTextColor(TFT_WHITE);
  tft.drawString("Touch the arrows in the corners", 240, 160);
  tft.calibrateTouch(cal, TFT_WHITE, TFT_BLACK, 24);
  tft.setTouchCalibrate(cal);
  prefs.putBytes("tcal", cal, sizeof(cal));
  forceFull = true;   // the screen was drawn outside the frame buffer
#endif
}

static void settingsAction() {
  switch (setSel) {
    case 0: snd::setVolume((snd::volume() + 1) % 4); prefs.putUChar("vol", snd::volume()); snd::point(); break;
    case 1: brightness = (brightness + 1) % 5; tft.setBrightness(BRIGHT[brightness]); prefs.putUChar("bright", brightness); break;
    case 2: calibrateTouch(); break;
    case 3:
      if (!confirmClear) { confirmClear = true; break; }
      scores::clearAll();
      confirmClear = false;
      snd::bonus();
      break;
    case 4: st = ST_MENU; break;
  }
}

static bool anyUp() { bool a = input::pressed(B_L1), b = input::pressed(B_R1); return a || b; }
static bool anyDown() { bool a = input::pressed(B_L2), b = input::pressed(B_R2); return a || b; }

#if USE_TOUCH
// ---------------------------------------------------------------------
//  TOUCH: tap, drag to scroll the game list, finger control in games
// ---------------------------------------------------------------------
static bool tDown = false, tMoved = false;
static int32_t tx0 = 0, ty0 = 0, tLastX = 0, tLastY = 0;
static int scroll0 = 0;

static bool inRect(int x, int y, int rx, int ry, int rw, int rh) { return x >= rx && x < rx + rw && y >= ry && y < ry + rh; }

static void touchTap(int x, int y) {
  bool back = (st == ST_MODE || st == ST_SETTINGS || st == ST_SCORES) && inRect(x, y, 0, 0, BACK_W, 40);
  if (st == ST_MENU) {
    if (y < LIST_Y || y >= LIST_Y + ROWS * ROW_H) return;
    int i = (y - LIST_Y + scrollPx) / ROW_H;
    if (i < 0 || i >= NUM_GAMES) return;
    sel = i; st = ST_MODE; snd::click();
  } else if (st == ST_MODE) {
    if (back) { st = ST_MENU; snd::click(); }
    else if (inRect(x, y, 50, 170, 170, 80)) { selB = false; startGame(); }
    else if (inRect(x, y, 260, 170, 170, 80)) { selB = true; startGame(); }
    else if (inRect(x, y, 170, 260, 140, 30)) openScores();
  } else if (st == ST_NAME) {
    for (int i = 0; i < NKEYS; i++) {
      int kx, ky;
      keyPos(i, kx, ky);
      if (inRect(x, y, kx, ky, KW, KH)) { kSel = i; keyPress(i); break; }
    }
  } else if (st == ST_SCORES) {
    if (back || inRect(x, y, 250, SC_BTN_Y, 120, 28)) leaveScores();
    else if (inRect(x, y, 110, SC_BTN_Y, 120, 28)) startGame();
    else if (inRect(x, y, 125, 44, 110, 24)) selB = false;
    else if (inRect(x, y, 245, 44, 110, 24)) selB = true;
  } else if (st == ST_SETTINGS) {
    if (back) { st = ST_MENU; confirmClear = false; snd::click(); return; }
    int i = (y - 56) / 44;
    if (y >= 56 && i >= 0 && i < 5) { if (i != 3) confirmClear = false; setSel = i; settingsAction(); }
  } else if (st == ST_PLAY) {
    if (y < 44) { st = ST_PAUSE; snd::stop(); }   // tap the top bar = pause
  } else if (st == ST_PAUSE || st == ST_OVER) {
    if (inRect(x, y, OV_L, OV_Y, OV_W, OV_H)) {
      if (st == ST_PAUSE) { st = ST_PLAY; nextStep = millis() + g->period(); } else startGame();
    } else if (inRect(x, y, OV_R, OV_Y, OV_W, OV_H)) {
      endGame(); st = ST_MENU; snd::click();
    }
  }
  dirty = true;
}

static void pollTouch(uint32_t now) {
  if (now - lastTouch < 20) return;
  lastTouch = now;
  int32_t x, y;
  bool d = tft.getTouch(&x, &y) > 0;
  bool gameTouch = st == ST_PLAY && g->wantsTouch() && !g->freeze;
  if (d) {
    input::touchActivity();
    if (!tDown) { tDown = true; tMoved = false; tx0 = x; ty0 = y; scroll0 = scrollPx; }
    else if (abs(x - tx0) > 10 || abs(y - ty0) > 10) tMoved = true;
    tLastX = x; tLastY = y;
    if (st == ST_MENU && tMoved) { scrollPx = scroll0 - (y - ty0); clampScroll(); dirty = true; }
    if (gameTouch && ty0 >= 44) g->touch(x, y, true);
  } else if (tDown) {
    tDown = false;
    if (gameTouch) g->touch(tLastX, tLastY, false);
    if (!tMoved) touchTap(tLastX, tLastY);
  }
}
#endif

// ---------------------------------------------------------------------
//  LOW-BATTERY PROTECTION (needs the 100k/100k divider on PIN_BAT)
// ---------------------------------------------------------------------
static void batteryEmpty() {
  if (st == ST_PLAY || st == ST_PAUSE) endGame();
  snd::stop();
  canvas.fillScreen(C_BG);
  canvas.drawRoundRect(170, 90, 120, 60, 8, (uint16_t)0xF800);
  canvas.fillRect(290, 108, 10, 24, (uint16_t)0xF800);
  canvas.fillRect(176, 96, 12, 48, (uint16_t)0xF800);
  canvas.setTextDatum(DT_MC);
  canvas.setFont(&fonts::FreeSansBold12pt7b);
  canvas.setTextColor(C_TXT);
  canvas.drawString("Battery empty", 240, 190);
  canvas.setFont(&fonts::FreeSans9pt7b);
  canvas.setTextColor(C_DIM);
  canvas.drawString("Please charge me (USB-C on the charger).", 240, 226);
  forceFull = true;
  pushFrame();
  snd::gameOver();
  uint32_t t = millis();
  while (millis() - t < 4000) { snd::update(); delay(10); }
  goSleep();
}

static void checkBattery(uint32_t now) {
#if PIN_BAT >= 0
  if (battery::percent() < 0) { batLow = false; lowSince = 0; return; }   // no battery / no divider
  uint16_t v = battery::mv();
  bool low = v < BAT_WARN_MV;
  if (low != batLow) { batLow = low; dirty = true; }
  if (v < BAT_OFF_MV) {
    if (!lowSince) lowSince = now | 1;
    else if (now - lowSince > 10000) batteryEmpty();   // 10 s below the limit, not a short dip
  } else lowSince = 0;
#endif
}

// ---------------------------------------------------------------------
//  FIRST START: touch calibration (OK skips, Settings can repeat it)
// ---------------------------------------------------------------------
static void firstRunCalibration() {
#if USE_TOUCH
  header("Welcome!");
  canvas.setTextDatum(DT_MC);
  canvas.setFont(&fonts::FreeSans9pt7b);
  canvas.setTextColor(C_TXT);
  canvas.drawString("Let's set up the touch screen.", 240, 110);
  canvas.drawString("Touch the screen to start, then touch", 240, 145);
  canvas.drawString("the tip of each arrow in the corners.", 240, 170);
  canvas.setTextColor(C_DIM);
  canvas.drawString("Press OK to skip (you can do it later in MENU).", 240, 230);
  forceFull = true;
  pushFrame();
  while (true) {
    input::update();
    if (input::pressed(B_OK) || input::pressed(B_MENU)) { prefs.putBool("tskip", true); break; }
    if (input::down(B_PWR) && input::heldMs(B_PWR) >= POWER_OFF_HOLD_MS) goSleep();
    int32_t x, y;
    if (tft.getTouch(&x, &y) > 0) {
      while (tft.getTouch(&x, &y) > 0) delay(20);   // wait for release
      calibrateTouch();
      break;
    }
    delay(20);
  }
  input::clear();
  forceFull = true;
  dirty = true;
#endif
}

// ---------------------------------------------------------------------
void setup() {
  power::bootCheck();
  Serial.begin(115200);
  input::begin();
  snd::begin();
  battery::begin();

  tft.init();
  tft.setRotation(1);
  tft.setBrightness(0);
  tft.fillScreen(TFT_BLACK);

  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(480, 320) || !(prevBuf = (uint16_t*)ps_malloc(480 * 320 * 2))) {
    tft.setBrightness(200);
    tft.setTextColor(TFT_RED);
    tft.drawString("No PSRAM! Check the OPI settings.", 10, 10);
    while (true) delay(1000);
  }

  C_BG = canvas.color565(16, 20, 28);
  C_HEAD = canvas.color565(36, 44, 62);
  C_SEL = canvas.color565(52, 84, 120);
  C_TXT = canvas.color565(235, 238, 242);
  C_CODE = canvas.color565(255, 206, 84);
  C_DIM = canvas.color565(140, 150, 165);
  C_PANEL = canvas.color565(40, 48, 66);
  C_ACC = canvas.color565(255, 206, 84);

  lcd.s = &canvas;
  lcd.bg = canvas.color565(196, 206, 182);
  lcd.ghost = canvas.color565(181, 192, 167);
  lcd.ink = canvas.color565(26, 30, 28);
  lcd.decor = canvas.color565(108, 118, 102);

  loadSettings();
  render();
  tft.setBrightness(BRIGHT[brightness]);
  if (needCal) firstRunCalibration();
  snd::start();
}

void loop() {
  uint32_t now = millis();
  input::update();
  snd::update();
  battery::update();

  // --- power: hold ON/OFF ---
  bool pwrShort = false;
  if (!pwrArmed) {
    if (!input::down(B_PWR)) pwrArmed = true;
    input::pressed(B_PWR);
  } else {
    pwrShort = input::pressed(B_PWR);
    if (input::down(B_PWR) && input::heldMs(B_PWR) >= POWER_OFF_HOLD_MS) {
      if (st == ST_PLAY || st == ST_PAUSE) endGame();
      goSleep();
    }
  }
  if (st != ST_PLAY && input::idleMs() > AUTO_SLEEP_MS) {
    if (st == ST_PAUSE) endGame();
    goSleep();
  }

  switch (st) {
    case ST_MENU:
      if (anyUp()) { sel = (sel + NUM_GAMES - 1) % NUM_GAMES; scrollToSel(); snd::click(); dirty = true; }
      if (anyDown()) { sel = (sel + 1) % NUM_GAMES; scrollToSel(); snd::click(); dirty = true; }
      if (input::pressed(B_OK)) { st = ST_MODE; snd::click(); dirty = true; }
      if (input::pressed(B_MENU)) { st = ST_SETTINGS; setSel = 0; confirmClear = false; dirty = true; }
      break;

    case ST_MODE: {
      bool l1 = input::pressed(B_L1), l2 = input::pressed(B_L2), r1 = input::pressed(B_R1), r2 = input::pressed(B_R2);
      if (l1) { selB = false; snd::click(); dirty = true; }
      if (r1) { selB = true; snd::click(); dirty = true; }
      if (l2 || r2) { openScores(); break; }
      if (input::pressed(B_OK)) startGame();
      if (input::pressed(B_MENU)) { st = ST_MENU; dirty = true; }
      break;
    }

    case ST_NAME: {
      bool l = input::pressed(B_L1) | input::pressed(B_L2), r = input::pressed(B_R1) | input::pressed(B_R2);
      if (l) { kSel = (kSel + NKEYS - 1) % NKEYS; dirty = true; }
      if (r) { kSel = (kSel + 1) % NKEYS; dirty = true; }
      if (input::pressed(B_OK)) keyPress(kSel);
      else if (input::pressed(B_MENU)) commitName();
      break;
    }

    case ST_SCORES: {
      bool l = input::pressed(B_L1) | input::pressed(B_L2), r = input::pressed(B_R1) | input::pressed(B_R2);
      if (l) { selB = false; snd::click(); dirty = true; }
      if (r) { selB = true; snd::click(); dirty = true; }
      if (input::pressed(B_OK)) startGame();
      else if (input::pressed(B_MENU)) leaveScores();
      break;
    }

    case ST_SETTINGS:
      if (anyUp()) { setSel = (setSel + 4) % 5; confirmClear = false; dirty = true; }
      if (anyDown()) { setSel = (setSel + 1) % 5; confirmClear = false; dirty = true; }
      if (input::pressed(B_OK)) { settingsAction(); dirty = true; }
      if (input::pressed(B_MENU)) { st = ST_MENU; confirmClear = false; dirty = true; }
      break;

    case ST_PLAY:
      if (input::pressed(B_OK) || pwrShort) { st = ST_PAUSE; snd::stop(); dirty = true; break; }
      if (input::pressed(B_MENU)) { endGame(); st = ST_MENU; snd::stop(); dirty = true; break; }
      if (g->freeze) {
        if ((int32_t)(now - g->freezeEnd) >= 0) {
          g->freeze = false;
          if (g->over) { st = ST_OVER; endGame(true); snd::gameOver(); }
          else { g->afterMiss(); nextStep = now + g->period(); }
          dirty = true;
        } else if (now - lastBlink >= 250) {
          lastBlink = now; blink = !blink; dirty = true;
        }
        break;
      }
      for (uint8_t b = B_L1; b <= B_R2; b++)
        if (input::pressed(b)) {
          g->press(b);
          dirty = true;
          if (g->freeze) break;
        }
      // fixed-rate steps; catch up (max 3) if drawing took longer than one step
      for (int n = 0; n < 3 && !g->freeze && (int32_t)(now - nextStep) >= 0; n++) {
        g->step();
        nextStep += g->period();
        if (!g->quietSteps()) snd::tick();
        dirty = true;
      }
      if ((int32_t)(now - nextStep) >= 0) nextStep = now + g->period();
      break;

    case ST_PAUSE:
      if (input::pressed(B_OK) || pwrShort) { st = ST_PLAY; nextStep = now + g->period(); dirty = true; }
      if (input::pressed(B_MENU)) { endGame(); st = ST_MENU; dirty = true; }
      break;

    case ST_OVER:
      if (input::pressed(B_OK)) startGame();
      if (input::pressed(B_MENU)) { st = ST_MENU; dirty = true; }
      break;
  }

#if USE_TOUCH
  pollTouch(now);
#endif
  checkBattery(now);

  if (dirty && now - lastDraw >= 25) {
    dirty = false;
    lastDraw = now;
    render();
  }
  input::clear();
  delay(1);
}
