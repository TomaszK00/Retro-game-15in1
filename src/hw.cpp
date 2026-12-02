#include "hw.h"
#include <esp_arduino_version.h>
#include "driver/rtc_io.h"
#include "driver/gpio.h"
#include "esp_sleep.h"

// =====================================================================
//  BUTTONS
// =====================================================================
namespace input {
static const uint8_t PINS[B_COUNT] = {PIN_BTN_PWR, PIN_BTN_MENU, PIN_BTN_OK, PIN_BTN_L1,
                                      PIN_BTN_L2,  PIN_BTN_R1,   PIN_BTN_R2};
static bool stable[B_COUNT], raw[B_COUNT], edge[B_COUNT];
static uint32_t chg[B_COUNT], downT[B_COUNT], lastAct = 0;

void begin() {
  for (int i = 0; i < B_COUNT; i++) {
    pinMode(PINS[i], INPUT_PULLUP);
    raw[i] = stable[i] = false;
    edge[i] = false;
  }
  delay(5);
  uint32_t now = millis();
  for (int i = 0; i < B_COUNT; i++) {
    raw[i] = stable[i] = digitalRead(PINS[i]) == LOW;  // held at boot: no press edge
    downT[i] = chg[i] = now;
  }
  lastAct = now;
}

void update() {
  uint32_t now = millis();
  for (int i = 0; i < B_COUNT; i++) {
    bool r = digitalRead(PINS[i]) == LOW;
    if (r != raw[i]) { raw[i] = r; chg[i] = now; }
    if (r != stable[i] && now - chg[i] >= DEBOUNCE_MS) {
      stable[i] = r;
      if (r) { edge[i] = true; downT[i] = now; }
      lastAct = now;
    }
  }
}

bool pressed(uint8_t b) { bool e = edge[b]; edge[b] = false; return e; }
bool down(uint8_t b) { return stable[b]; }
uint32_t heldMs(uint8_t b) { return stable[b] ? millis() - downT[b] : 0; }
uint32_t idleMs() { return millis() - lastAct; }
void clear() { for (int i = 0; i < B_COUNT; i++) edge[i] = false; }
void touchActivity() { lastAct = millis(); }
}  // namespace input

// =====================================================================
//  SOUND  (LEDC PWM, non-blocking note queue)
// =====================================================================
namespace snd {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
#define SPK_CH PIN_SPK
#else
#define SPK_CH 0
#endif
struct Note { uint16_t f, ms; };
static Note q[32];
static uint8_t qh = 0, qt = 0;
static bool playing = false;
static uint32_t noteEnd = 0;
static uint8_t vol = 2;
static const uint16_t DUTY[4] = {0, 25, 110, 512};  // 10-bit

static void out(uint16_t f) {
  if (f == 0 || vol == 0) { ledcWrite(SPK_CH, 0); return; }
  ledcWriteTone(SPK_CH, f);
  ledcWrite(SPK_CH, DUTY[vol]);
}

void begin() {
#if PIN_AMP_SD >= 0
  pinMode(PIN_AMP_SD, INPUT);  // released: the module's pull-up switches the amplifier on
#endif
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttachChannel(PIN_SPK, 2000, 10, 0);
#else
  ledcSetup(0, 2000, 10);
  ledcAttachPin(PIN_SPK, 0);
#endif
  ledcWrite(SPK_CH, 0);
}

void tone(uint16_t f, uint16_t ms) {
  uint8_t n = (qt + 1) % 32;
  if (n == qh) return;
  q[qt] = {f, ms};
  qt = n;
}

void stop() { qh = qt = 0; playing = false; ledcWrite(SPK_CH, 0); }

void update() {
  uint32_t now = millis();
  if (playing && (int32_t)(now - noteEnd) < 0) return;
  if (qh == qt) {
    if (playing) { ledcWrite(SPK_CH, 0); playing = false; }
    return;
  }
  Note n = q[qh];
  qh = (qh + 1) % 32;
  out(n.f);
  noteEnd = now + n.ms;
  playing = true;
}

void setVolume(uint8_t v) { vol = v > 3 ? 3 : v; }
uint8_t volume() { return vol; }
static bool idle() { return !playing && qh == qt; }

void click() { if (idle()) tone(2600, 12); }
void tick() { if (idle()) tone(3200, 5); }
void point() { stop(); tone(1760, 40); }
void bonus() { stop(); tone(1320, 70); tone(1760, 70); tone(2350, 120); }
void miss() {
  stop();
  for (int i = 0; i < 3; i++) { tone(440, 130); tone(0, 70); }
}
void gameOver() {
  stop();
  tone(880, 150); tone(698, 150); tone(587, 150); tone(440, 400);
}
void start() { stop(); tone(988, 60); tone(1319, 60); tone(1976, 120); }
}  // namespace snd

// =====================================================================
//  POWER  (deep sleep, wake-up with the ON/OFF button)
// =====================================================================
namespace power {
static void enterSleep() {
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, LOW);
  pinMode(PIN_SPK, OUTPUT);
  digitalWrite(PIN_SPK, LOW);
  gpio_hold_en((gpio_num_t)PIN_TFT_BL);
  gpio_hold_en((gpio_num_t)PIN_SPK);
#if PIN_AMP_SD >= 0
  pinMode(PIN_AMP_SD, OUTPUT);
  digitalWrite(PIN_AMP_SD, LOW);  // amplifier off while sleeping
  gpio_hold_en((gpio_num_t)PIN_AMP_SD);
#endif
  gpio_deep_sleep_hold_en();

  pinMode(PIN_BTN_PWR, INPUT_PULLUP);
  while (digitalRead(PIN_BTN_PWR) == LOW) delay(10);  // wait for release
  delay(60);

  rtc_gpio_pullup_en((gpio_num_t)PIN_BTN_PWR);
  rtc_gpio_pulldown_dis((gpio_num_t)PIN_BTN_PWR);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_BTN_PWR, 0);
  esp_deep_sleep_start();
}

void bootCheck() {
  gpio_hold_dis((gpio_num_t)PIN_TFT_BL);
  gpio_hold_dis((gpio_num_t)PIN_SPK);
#if PIN_AMP_SD >= 0
  gpio_hold_dis((gpio_num_t)PIN_AMP_SD);
#endif
  gpio_deep_sleep_hold_dis();
  if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
    rtc_gpio_deinit((gpio_num_t)PIN_BTN_PWR);
    pinMode(PIN_BTN_PWR, INPUT_PULLUP);
    uint32_t t = millis();
    while (digitalRead(PIN_BTN_PWR) == LOW) {
      if (millis() - t >= POWER_ON_HOLD_MS) return;  // power on
      delay(5);
    }
    enterSleep();  // press too short - keep sleeping
  }
}

void sleepNow() {
  snd::stop();
  tft.setBrightness(0);
  tft.sleep();
  delay(20);
  enterSleep();
}
}  // namespace power

// =====================================================================
//  BATTERY
// =====================================================================
namespace battery {
static float filt = 0;
static uint32_t lastT = 0;
static uint16_t readMv() {
#if PIN_BAT >= 0
  return (uint16_t)(analogReadMilliVolts(PIN_BAT) * BAT_DIVIDER);
#else
  return 0;
#endif
}
void begin() {
#if PIN_BAT >= 0
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_BAT, ADC_11db);
  filt = readMv();
#endif
}
void update() {
#if PIN_BAT >= 0
  if (millis() - lastT < 2000) return;
  lastT = millis();
  filt = filt * 0.85f + readMv() * 0.15f;
#endif
}
uint16_t mv() { return (uint16_t)filt; }
int percent() {
#if PIN_BAT >= 0
  if (filt < 2500) return -1;  // not connected
  int p = (int)((filt - BAT_EMPTY_MV) * 100 / (BAT_FULL_MV - BAT_EMPTY_MV));
  return p < 0 ? 0 : p > 100 ? 100 : p;
#else
  return -1;
#endif
}
}  // namespace battery
