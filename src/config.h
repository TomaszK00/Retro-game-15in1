#pragma once
// =====================================================================
//  PIN CONFIGURATION  (ESP32-S3 N16R8)
//  Note: GPIO 26-37 are used by Flash/PSRAM (OPI) - do not use!
//        GPIO 19/20 = USB, 43/44 = UART0, 0/3/45/46 = strapping pins.
// =====================================================================

// ---------- ILI9488 480x320 display (SPI) ----------
#define PIN_TFT_SCLK 12
#define PIN_TFT_MOSI 11   // display SDI(MOSI) + touch T_DIN
#define PIN_TFT_MISO 13   // touch T_DO ONLY. Do NOT connect display SDO(MISO)!
#define PIN_TFT_CS   10
#define PIN_TFT_DC    9
#define PIN_TFT_RST  14
#define PIN_TFT_BL   21   // LED (backlight), PWM
#define TFT_SPI_FREQ 40000000   // long wires / glitches: use 27000000
#define TFT_INVERT   false      // set true if colours are inverted
#define TFT_BGR      false      // set true if red and blue are swapped

// ---------- XPT2046 touch (same SPI bus) ----------
#define USE_TOUCH    1          // 0 = disable touch support
#define PIN_TOUCH_CS 8          // T_CS  (T_CLK->12, T_DIN->11, T_DO->13, T_IRQ not connected)

// ---------- Buttons (other pin to GND, internal pull-up) ----------
#define PIN_BTN_PWR   2   // ON/OFF  (must be RTC GPIO 0..21 - wakes from sleep)
#define PIN_BTN_MENU  4   // MENU / EXIT
#define PIN_BTN_OK    5   // PAUSE / OK
#define PIN_BTN_L1    6   // left top
#define PIN_BTN_L2    7   // left bottom
#define PIN_BTN_R1   15   // right top
#define PIN_BTN_R2   16   // right bottom

// ---------- Sound (PAM8302 amplifier: GPIO17 -> A+, A- -> GND) ----------
#define PIN_SPK      17   // PAM8302 A+
#define PIN_AMP_SD   18   // PAM8302 SD: LOW = amplifier off (used in sleep), -1 if not connected

// ---------- Battery sense (100k/100k divider from VBAT) ----------
#define PIN_BAT       1   // ADC1_CH0;  set -1 if not connected (disables low-battery protection!)
#define BAT_DIVIDER   2.0f
#define BAT_EMPTY_MV  3350
#define BAT_FULL_MV   4150
#define BAT_WARN_MV   3500   // below: "LOW BATTERY" warning
#define BAT_OFF_MV    3350   // below for 10 s: save and go to sleep (protects the LiPo)

// ---------- Timing ----------
#define DEBOUNCE_MS         12
#define POWER_OFF_HOLD_MS 1500   // hold ON/OFF = power off
#define POWER_ON_HOLD_MS   400   // hold ON/OFF = power on
#define AUTO_SLEEP_MS  (5UL * 60UL * 1000UL)  // auto-sleep in menu/pause
