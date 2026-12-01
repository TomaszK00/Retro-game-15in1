// =====================================================================
//  RETRO LCD 15in1  -  LCD game console on ESP32-S3 + ILI9488
// =====================================================================
#include "hw.h"
#include "lcd.h"
#include "game.h"
#include <Preferences.h>

LGFX tft;
LGFX_Sprite canvas(&tft);
static LCD lcd;
static Preferences prefs;

enum State { ST_MENU, ST_MODE, ST_PLAY, ST_PAUSE, ST_OVER, ST_SETTINGS };
static State st = ST_MENU;
static int sel = 0, scrollTop = 0, setSel = 0;
static bool selB = false, newRecord = false, blink = false, pwrArmed = false, confirmClear = false;
static Game* g = nullptr;
static uint32_t nextStep = 0, lastBlink = 0, lastDraw = 0, lastTouch = 0;
static bool dirty = true;
static uint16_t hs[NUM_GAMES][2];
static uint8_t brightness = 4;

static const int ROWS = 8, ROW_H = 31, LIST_Y = 44;
static uint16_t C_BG, C_HEAD, C_SEL, C_TXT, C_CODE, C_DIM, C_PANEL, C_ACC;

static const uint8_t BRIGHT[5] = {40, 80, 130, 190, 255};

// ---------------------------------------------------------------------
static void loadSettings() {
  prefs.begin("retrolcd", false);
  brightness = prefs.getUChar("bright", 4);
  if (brightness > 4) brightness = 4;
  snd::setVolume(prefs.getUChar("vol", 2));
  for (int i = 0; i < NUM_GAMES; i++) {
    char k[8];
    snprintf(k, sizeof(k), "h%da", i); hs[i][0] = prefs.getUShort(k, 0);
    snprintf(k, sizeof(k), "h%db", i); hs[i][1] = prefs.getUShort(k, 0);
  }
#if USE_TOUCH
  uint16_t cal[8];
  if (prefs.getBytesLength("tcal") == sizeof(cal)) {
    prefs.getBytes("tcal", cal, sizeof(cal));
    tft.setTouchCalibrate(cal);
  }
#endif
}

static void saveRecord(int gi, bool b, uint16_t v) {
  char k[8];
  snprintf(k, sizeof(k), "h%d%c", gi, b ? 'b' : 'a');
  prefs.putUShort(k, v);
}

static void goSleep() {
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

static void header(const char* t) {
  canvas.fillScreen(C_BG);
  canvas.fillRect(0, 0, 480, 38, C_HEAD);
  canvas.setFont(&fonts::FreeSansBold12pt7b);
  canvas.setTextDatum(DT_ML);
  canvas.setTextColor(C_TXT);
  canvas.drawString(t, 12, 19);
  drawBattery(438, 12);
}

static void footer(const char* t) {
  canvas.setFont(&fonts::Font2);
  canvas.setTextDatum(DT_MC);
  canvas.setTextColor(C_DIM);
  canvas.drawString(t, 240, 308);
}

static void drawMenu() {
  header("RETRO LCD  15in1");
  if (sel < scrollTop) scrollTop = sel;
  if (sel >= scrollTop + ROWS) scrollTop = sel - ROWS + 1;
  for (int r = 0; r < ROWS; r++) {
    int i = scrollTop + r;
    if (i >= NUM_GAMES) break;
    int y = LIST_Y + r * ROW_H;
    if (i == sel) canvas.fillRoundRect(6, y, 468, ROW_H - 3, 6, C_SEL);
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
    snprintf(buf, sizeof(buf), "A:%3u  B:%3u", hs[i][0], hs[i][1]);
    canvas.drawString(buf, 462, y + 14);
  }
  // scroll bar
  int h = 248 * ROWS / NUM_GAMES;
  int y0 = LIST_Y + (248 - h) * scrollTop / (NUM_GAMES - ROWS);
  canvas.fillRoundRect(476, y0, 3, h, 1, C_DIM);
  footer("L1/R1 up  L2/R2 down  OK select  MENU settings");
}

static void drawMode() {
  Game* gm = GAMES[sel];
  char t[40];
  snprintf(t, sizeof(t), "%s  %s", gm->code(), gm->title());
  header(t);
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
    snprintf(t, sizeof(t), "record: %u", hs[sel][m]);
    canvas.drawString(t, x + 85, 230);
  }
  footer("L - game A   R - game B   OK start   MENU back");
}

static void drawSettings() {
  header("SETTINGS");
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
  lcd.Dtext(t, 270, 22, DT_MC, &fonts::Font2);
  lcd.number(392, 5, g->score, 3, 22, 34, 5);
}

static void overlay(const char* t1, const char* t2, const char* t3) {
  canvas.fillRoundRect(90, 100, 300, 124, 12, C_PANEL);
  canvas.drawRoundRect(90, 100, 300, 124, 12, C_ACC);
  canvas.setTextDatum(DT_MC);
  canvas.setFont(&fonts::FreeSansBold12pt7b);
  canvas.setTextColor(C_TXT);
  canvas.drawString(t1, 240, 128);
  canvas.setFont(&fonts::FreeSans9pt7b);
  if (t2) { canvas.setTextColor(C_CODE); canvas.drawString(t2, 240, 164); }
  canvas.setFont(&fonts::Font2);
  canvas.setTextColor(C_DIM);
  canvas.drawString(t3, 240, 200);
}

static void drawGame() {
  canvas.fillScreen(lcd.bg);
  for (uint8_t p = 0; p < 3; p++) {
    lcd.pass = p;
    g->draw(lcd);
    drawHud();
  }
  if (st == ST_PAUSE) overlay("PAUSED", nullptr, "OK - resume    MENU - quit");
  if (st == ST_OVER) {
    char t[40];
    snprintf(t, sizeof(t), newRecord ? "Score: %u  NEW RECORD!" : "Score: %u", g->score);
    overlay("GAME OVER", t, "OK - play again    MENU - quit");
  }
}

static void render() {
  switch (st) {
    case ST_MENU: drawMenu(); break;
    case ST_MODE: drawMode(); break;
    case ST_SETTINGS: drawSettings(); break;
    default: drawGame(); break;
  }
  canvas.pushSprite(0, 0);
}

// ---------------------------------------------------------------------
//  STATE LOGIC
// ---------------------------------------------------------------------
static void startGame() {
  g = GAMES[sel];
  g->begin(selB);
  newRecord = false;
  st = ST_PLAY;
  snd::start();
  nextStep = millis() + 900;
  dirty = true;
}

static void endGame() {
  if (!g) return;
  int gi = sel;
  if (g->score > hs[gi][selB]) {
    hs[gi][selB] = g->score;
    saveRecord(gi, selB, g->score);
    newRecord = true;
  }
}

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
#endif
}

static void settingsAction() {
  switch (setSel) {
    case 0: snd::setVolume((snd::volume() + 1) % 4); prefs.putUChar("vol", snd::volume()); snd::point(); break;
    case 1: brightness = (brightness + 1) % 5; tft.setBrightness(BRIGHT[brightness]); prefs.putUChar("bright", brightness); break;
    case 2: calibrateTouch(); break;
    case 3:
      if (!confirmClear) { confirmClear = true; break; }
      for (int i = 0; i < NUM_GAMES; i++) { hs[i][0] = hs[i][1] = 0; saveRecord(i, false, 0); saveRecord(i, true, 0); }
      confirmClear = false;
      snd::bonus();
      break;
    case 4: st = ST_MENU; break;
  }
}

static bool anyUp() { bool a = input::pressed(B_L1), b = input::pressed(B_R1); return a || b; }
static bool anyDown() { bool a = input::pressed(B_L2), b = input::pressed(B_R2); return a || b; }

#if USE_TOUCH
static void handleTap(int x, int y) {
  input::touchActivity();
  if (st == ST_MENU) {
    if (y < LIST_Y || y >= LIST_Y + ROWS * ROW_H) return;
    int i = scrollTop + (y - LIST_Y) / ROW_H;
    if (i >= NUM_GAMES) return;
    if (i == sel) { st = ST_MODE; } else sel = i;
    snd::click(); dirty = true;
  } else if (st == ST_MODE) {
    if (y >= 170 && y <= 250) {
      if (x >= 50 && x <= 220) { selB = false; startGame(); }
      else if (x >= 260 && x <= 430) { selB = true; startGame(); }
    }
  } else if (st == ST_SETTINGS) {
    int i = (y - 56) / 44;
    if (y >= 56 && i >= 0 && i < 5) {
      if (i != 3) confirmClear = false;
      setSel = i; settingsAction(); dirty = true;
    }
  } else if (st == ST_PAUSE || st == ST_OVER) {
    if (st == ST_PAUSE) { st = ST_PLAY; nextStep = millis() + g->period(); }
    else startGame();
    dirty = true;
  }
}
#endif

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
  if (!canvas.createSprite(480, 320)) {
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
      if (anyUp()) { sel = (sel + NUM_GAMES - 1) % NUM_GAMES; snd::click(); dirty = true; }
      if (anyDown()) { sel = (sel + 1) % NUM_GAMES; snd::click(); dirty = true; }
      if (input::pressed(B_OK)) { st = ST_MODE; snd::click(); dirty = true; }
      if (input::pressed(B_MENU)) { st = ST_SETTINGS; setSel = 0; confirmClear = false; dirty = true; }
      break;

    case ST_MODE: {
      bool l1 = input::pressed(B_L1), l2 = input::pressed(B_L2), r1 = input::pressed(B_R1), r2 = input::pressed(B_R2);
      if (l1 || l2) { selB = false; snd::click(); dirty = true; }
      if (r1 || r2) { selB = true; snd::click(); dirty = true; }
      if (input::pressed(B_OK)) startGame();
      if (input::pressed(B_MENU)) { st = ST_MENU; dirty = true; }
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
          if (g->over) { endGame(); st = ST_OVER; snd::gameOver(); }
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
      if (!g->freeze && (int32_t)(now - nextStep) >= 0) {
        g->step();
        nextStep = now + g->period();
        snd::tick();
        dirty = true;
      }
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
  if (st != ST_PLAY && now - lastTouch >= 40) {
    lastTouch = now;
    static bool wasT = false;
    int32_t tx, ty;
    bool t = tft.getTouch(&tx, &ty) > 0;
    if (t && !wasT) handleTap(tx, ty);
    wasT = t;
  }
#endif

  if (dirty && now - lastDraw >= 25) {
    dirty = false;
    lastDraw = now;
    render();
  }
  input::clear();
  delay(1);
}
