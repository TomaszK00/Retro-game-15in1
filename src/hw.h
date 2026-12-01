#pragma once
#define LGFX_USE_V1
#include <Arduino.h>
#include <LovyanGFX.hpp>
#include "config.h"

// ---------------------------------------------------------------------
//  ILI9488 + XPT2046 display driver (LovyanGFX)
// ---------------------------------------------------------------------
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ILI9488 _panel;
  lgfx::Bus_SPI _bus;
  lgfx::Light_PWM _light;
#if USE_TOUCH
  lgfx::Touch_XPT2046 _touch;
#endif
public:
  LGFX() {
    {
      auto cfg = _bus.config();
      cfg.spi_host = SPI2_HOST;
      cfg.spi_mode = 0;
      cfg.freq_write = TFT_SPI_FREQ;
      cfg.freq_read = 16000000;
      cfg.spi_3wire = false;
      cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = PIN_TFT_SCLK;
      cfg.pin_mosi = PIN_TFT_MOSI;
      cfg.pin_miso = PIN_TFT_MISO;
      cfg.pin_dc = PIN_TFT_DC;
      _bus.config(cfg);
      _panel.setBus(&_bus);
    }
    {
      auto cfg = _panel.config();
      cfg.pin_cs = PIN_TFT_CS;
      cfg.pin_rst = PIN_TFT_RST;
      cfg.pin_busy = -1;
      cfg.panel_width = 320;
      cfg.panel_height = 480;
      cfg.offset_x = 0;
      cfg.offset_y = 0;
      cfg.offset_rotation = 0;
      cfg.readable = false;
      cfg.invert = TFT_INVERT;
      cfg.rgb_order = TFT_BGR;
      cfg.dlen_16bit = false;
      cfg.bus_shared = true;
      _panel.config(cfg);
    }
    {
      auto cfg = _light.config();
      cfg.pin_bl = PIN_TFT_BL;
      cfg.invert = false;
      cfg.freq = 12000;
      cfg.pwm_channel = 7;
      _light.config(cfg);
      _panel.setLight(&_light);
    }
#if USE_TOUCH
    {
      auto cfg = _touch.config();
      cfg.x_min = 300;  cfg.x_max = 3900;
      cfg.y_min = 200;  cfg.y_max = 3800;
      cfg.pin_int = -1;
      cfg.bus_shared = true;
      cfg.offset_rotation = 0;
      cfg.spi_host = SPI2_HOST;
      cfg.freq = 1000000;
      cfg.pin_sclk = PIN_TFT_SCLK;
      cfg.pin_mosi = PIN_TFT_MOSI;
      cfg.pin_miso = PIN_TFT_MISO;
      cfg.pin_cs = PIN_TOUCH_CS;
      _touch.config(cfg);
      _panel.setTouch(&_touch);
    }
#endif
    setPanel(&_panel);
  }
};

extern LGFX tft;
extern LGFX_Sprite canvas;

// ---------------------------------------------------------------------
enum Btn : uint8_t { B_PWR = 0, B_MENU, B_OK, B_L1, B_L2, B_R1, B_R2, B_COUNT };

namespace input {
void begin();
void update();
bool pressed(uint8_t b);   // press edge (since last clear)
bool down(uint8_t b);
uint32_t heldMs(uint8_t b);
uint32_t idleMs();
void clear();
void touchActivity();
}

namespace snd {
void begin();
void update();
void tone(uint16_t f, uint16_t ms);
void stop();
void setVolume(uint8_t v);  // 0..3
uint8_t volume();
void click();
void tick();
void point();
void bonus();
void miss();
void gameOver();
void start();
}

namespace power {
void bootCheck();
void sleepNow();
}

namespace battery {
void begin();
void update();
uint16_t mv();
int percent();  // -1 = no measurement
}
