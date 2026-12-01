#pragma once
#include "hw.h"

// LCD-style drawing: every game element is a "segment" that always
// shows a faint ghost, and is drawn black when active.
// A game draws its scene 3 times: P_DECOR (background), P_GHOST (ghosts), P_INK (active).
enum : uint8_t { P_DECOR = 0, P_GHOST = 1, P_INK = 2 };
enum : uint8_t { DT_TL = 0, DT_TC = 1, DT_TR = 2, DT_ML = 4, DT_MC = 5, DT_MR = 6 };

struct LCD {
  LGFX_Sprite* s = nullptr;
  uint8_t pass = P_DECOR;
  uint16_t bg = 0, ghost = 0, ink = 0, decor = 0;

  bool col(bool on, uint16_t& c) const {
    if (pass == P_GHOST) { c = ghost; return true; }
    if (pass == P_INK && on) { c = ink; return true; }
    return false;
  }
  bool dcol(uint16_t& c) const {
    if (pass == P_DECOR) { c = decor; return true; }
    return false;
  }

  // ---- segments ----
  void rect(int x, int y, int w, int h, bool on) { uint16_t c; if (col(on, c)) s->fillRect(x, y, w, h, c); }
  void rrect(int x, int y, int w, int h, int r, bool on) { uint16_t c; if (col(on, c)) s->fillRoundRect(x, y, w, h, r, c); }
  void circ(int x, int y, int r, bool on) { uint16_t c; if (col(on, c)) s->fillCircle(x, y, r, c); }
  void ring(int x, int y, int r, int th, bool on) { uint16_t c; if (col(on, c)) s->fillArc(x, y, r - th, r, 0, 360, c); }
  void ell(int x, int y, int rx, int ry, bool on) { uint16_t c; if (col(on, c)) s->fillEllipse(x, y, rx, ry, c); }
  void tri(int x0, int y0, int x1, int y1, int x2, int y2, bool on) { uint16_t c; if (col(on, c)) s->fillTriangle(x0, y0, x1, y1, x2, y2, c); }
  void line(int x0, int y0, int x1, int y1, bool on, float r = 2.0f) { uint16_t c; if (col(on, c)) s->drawWideLine(x0, y0, x1, y1, r, c); }
  void arc(int x, int y, int r0, int r1, float a0, float a1, bool on) { uint16_t c; if (col(on, c)) s->fillArc(x, y, r0, r1, a0, a1, c); }

  // ---- decorations (static background) ----
  void Drect(int x, int y, int w, int h) { uint16_t c; if (dcol(c)) s->fillRect(x, y, w, h, c); }
  void Drrect(int x, int y, int w, int h, int r) { uint16_t c; if (dcol(c)) s->fillRoundRect(x, y, w, h, r, c); }
  void Dbox(int x, int y, int w, int h, int th) {
    uint16_t c;
    if (!dcol(c)) return;
    s->fillRect(x, y, w, th, c); s->fillRect(x, y + h - th, w, th, c);
    s->fillRect(x, y, th, h, c); s->fillRect(x + w - th, y, th, h, c);
  }
  void Dcirc(int x, int y, int r) { uint16_t c; if (dcol(c)) s->fillCircle(x, y, r, c); }
  void Dell(int x, int y, int rx, int ry) { uint16_t c; if (dcol(c)) s->fillEllipse(x, y, rx, ry, c); }
  void Dtri(int x0, int y0, int x1, int y1, int x2, int y2) { uint16_t c; if (dcol(c)) s->fillTriangle(x0, y0, x1, y1, x2, y2, c); }
  void Dline(int x0, int y0, int x1, int y1, float r = 2.0f) { uint16_t c; if (dcol(c)) s->drawWideLine(x0, y0, x1, y1, r, c); }
  void Darc(int x, int y, int r0, int r1, float a0, float a1) { uint16_t c; if (dcol(c)) s->fillArc(x, y, r0, r1, a0, a1, c); }
  void Dtext(const char* t, int x, int y, uint8_t datum, const lgfx::IFont* f) {
    uint16_t c;
    if (!dcol(c)) return;
    s->setFont(f); s->setTextDatum(datum); s->setTextColor(c); s->drawString(t, x, y);
  }
  void itext(const char* t, int x, int y, uint8_t datum, const lgfx::IFont* f, bool on = true) {
    if (pass != P_INK || !on) return;
    s->setFont(f); s->setTextDatum(datum); s->setTextColor(ink); s->drawString(t, x, y);
  }

  // ---- 7-segment display ----
  void digit(int x, int y, int d, int w, int h, int t) {
    static const uint8_t M[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    uint8_t m = (d >= 0 && d <= 9) ? M[d] : 0;
    int hh = h / 2;
    rect(x + t, y, w - 2 * t, t, m & 0x01);                 // a
    rect(x + w - t, y + t, t, hh - t, m & 0x02);            // b
    rect(x + w - t, y + hh + 1, t, hh - t - 1, m & 0x04);   // c
    rect(x + t, y + h - t, w - 2 * t, t, m & 0x08);         // d
    rect(x, y + hh + 1, t, hh - t - 1, m & 0x10);           // e
    rect(x, y + t, t, hh - t, m & 0x20);                    // f
    rect(x + t, y + hh - t / 2, w - 2 * t, t, m & 0x40);    // g
  }
  void number(int x, int y, int v, int nd, int w, int h, int t) {
    for (int i = nd - 1; i >= 0; i--) {
      bool blank = (v == 0 && i < nd - 1);
      digit(x + i * (w + 6), y, blank ? -1 : v % 10, w, h, t);
      v /= 10;
    }
  }

  // ---- figures (original, simple) ----
  // arms: 0 = down, 1 = up, 2 = forward, 3 = none
  void person(int x, int y, bool on, uint8_t arms = 0, int8_t face = 1) {
    circ(x, y - 44, 7, on);
    rrect(x - 7, y - 36, 14, 20, 3, on);
    line(x - 4, y - 16, x - 7, y, on, 2.5f);
    line(x + 4, y - 16, x + 7, y, on, 2.5f);
    if (arms == 0) {
      line(x - 7, y - 33, x - 12, y - 20, on, 2); line(x + 7, y - 33, x + 12, y - 20, on, 2);
    } else if (arms == 1) {
      line(x - 7, y - 33, x - 13, y - 48, on, 2); line(x + 7, y - 33, x + 13, y - 48, on, 2);
    } else if (arms == 2) {
      line(x, y - 32, x + 18 * face, y - 30, on, 2.2f);
    }
  }
  void mini(int x, int y, bool on) {
    circ(x, y - 26, 5, on);
    rrect(x - 4, y - 20, 8, 12, 2, on);
    line(x - 2, y - 8, x - 4, y, on, 1.8f);
    line(x + 2, y - 8, x + 4, y, on, 1.8f);
    line(x - 4, y - 18, x - 9, y - 11, on, 1.5f);
    line(x + 4, y - 18, x + 9, y - 11, on, 1.5f);
  }
};
