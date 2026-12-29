/***************************************************************************************
   panels.cpp — the page graphics (panels.h; Expansion_Page_Graphics.md 0.4).

   The parts: a digital window (a framed value), a moving tape behind a fixed pointer
   window with a target bug and a limit bar, a compass card turned to the heading with a
   heading bug, a course needle and a target diamond, an orbit drawn from Ap, Pe and the
   body's radius, a bar meter, and a framed plot with its scales. Colours: green live,
   cyan a target, sky blue a body and its air, orange caution, red a limit, yellow the
   vessel, violet the target vessel, magenta a planned course or angle.

   P22's corridor and chute bands are KerbalDisplayCommon's rules (v3.14.0: kdcReCorridor,
   kdcChuteEnvelope, kdcChuteSafeSpeed), the ones the Information Display's RE-ENTRY
   screen and the Annunciator's CHUTE ENV use, so no two displays disagree.
****************************************************************************************/
#include "panels.h"
#include "config.h"
#include "screen.h"
#include "settings.h"
#include "simpit_link.h"
#include "ap_frames.h"
#include "programs.h"
#include "recorder.h"
#include "dsky.h"
#include <KerbalDisplayCommon.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static const uint32_t PANEL_REFRESH_MS = 200;     // the live parts: 5 a second at most
static const uint32_t TRAIL_MS = 1000;            // the flight trail: one sample a second
static const uint16_t TRAIL_N = 240;              // samples kept; halved when full (the whole flight, coarser)
static const uint8_t  TGT_N = 60;                 // P41's trail: the last minute

/* The drawing goes through a clip (0.11.0): while the verbs' registers take the top of the
   right side (screen.cpp), nothing above panelClipTop's y is drawn. Shapes that cross it
   are cut there; text whose top is above it is left out. Each page keeps its layout. */
static int16_t g_clipY;
struct ClipGfx {
  static KCM_TFT &t() { return screenTft(); }
  static bool in(int16_t y) { return y >= g_clipY; }
  void drawPixel(int16_t x, int16_t y, uint16_t c) { if (in(y)) t().drawPixel(x, y, c); }
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t c) { if (in(y)) t().drawFastHLine(x, y, w, c); }
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t c) {
    if (y < g_clipY) { h = (int16_t)(h - (g_clipY - y)); y = g_clipY; }
    if (h > 0) t().drawFastVLine(x, y, h, c);
  }
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) {
    if (y < g_clipY) { h = (int16_t)(h - (g_clipY - y)); y = g_clipY; }
    if (w > 0 && h > 0) t().fillRect(x, y, w, h, c);
  }
  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) {
    if (in(y)) { t().drawRect(x, y, w, h, c); return; }
    drawFastHLine(x, (int16_t)(y + h - 1), w, c); drawFastVLine(x, y, h, c); drawFastVLine((int16_t)(x + w - 1), y, h, c);
  }
  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t c) {
    if (in(y0) && in(y1)) { t().drawLine(x0, y0, x1, y1, c); return; }
    if (!in(y0) && !in(y1)) return;
    float f = (float)(g_clipY - y0) / (float)(y1 - y0);
    int16_t xc = (int16_t)lrintf(x0 + f * (x1 - x0));
    if (!in(y0)) t().drawLine(xc, g_clipY, x1, y1, c); else t().drawLine(x0, y0, xc, g_clipY, c);
  }
  void drawCircle(int16_t cx, int16_t cy, int16_t r, uint16_t c) {
    if (in((int16_t)(cy - r))) { t().drawCircle(cx, cy, r, c); return; }
    if (!in((int16_t)(cy + r))) return;
    for (int16_t i = 0; i < 4 * r + 8; i++) {          // a cut circle, point by point
      float a = (float)i / (4 * r + 8) * 2.0f * (float)M_PI;
      drawPixel((int16_t)lrintf(cx + r * cosf(a)), (int16_t)lrintf(cy + r * sinf(a)), c);
    }
  }
  void fillCircle(int16_t cx, int16_t cy, int16_t r, uint16_t c) {
    if (in((int16_t)(cy - r))) { t().fillCircle(cx, cy, r, c); return; }
    for (int16_t dy = -r; dy <= r; dy++) {
      int16_t hw = (int16_t)lrintf(sqrtf((float)(r * r - dy * dy)));
      drawFastHLine((int16_t)(cx - hw), (int16_t)(cy + dy), (int16_t)(2 * hw + 1), c);
    }
  }
  void fillTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t c) {
    if (in(y0) && in(y1) && in(y2)) { t().fillTriangle(x0, y0, x1, y1, x2, y2, c); return; }
    int16_t ylo = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2), yhi = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    for (int16_t y = ylo < g_clipY ? g_clipY : ylo; y <= yhi; y++) {   // scan lines below the cut
      float xs[3]; uint8_t n = 0;
      const int16_t P[3][2] = { { x0, y0 }, { x1, y1 }, { x2, y2 } };
      for (uint8_t e = 0; e < 3; e++) {
        const int16_t *a = P[e], *b = P[(e + 1) % 3];
        if ((y >= a[1] && y < b[1]) || (y >= b[1] && y < a[1])) xs[n++] = a[0] + (float)(y - a[1]) * (b[0] - a[0]) / (float)(b[1] - a[1]);
      }
      if (n >= 2) { float l = fminf(xs[0], xs[1]), h = fmaxf(xs[0], xs[1]); t().drawFastHLine((int16_t)lrintf(l), y, (int16_t)(lrintf(h) - lrintf(l) + 1), c); }
    }
  }
  void drawTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t c) {
    drawLine(x0, y0, x1, y1, c); drawLine(x1, y1, x2, y2, c); drawLine(x2, y2, x0, y0, c);
  }
};
static ClipGfx g_gfx;
void panelClipTop(int16_t y) { g_clipY = y; }
#define TFT (g_gfx)
static const ILI9341_t3_font_t *F12() { return screenFont(0); }
static const ILI9341_t3_font_t *F16() { return screenFont(1); }
static const ILI9341_t3_font_t *F20() { return screenFont(2); }

static const uint16_t C_BG = TFT_BLACK, C_FRAME = TFT_GREY, C_LBL = TFT_LIGHT_GREY;
static const uint16_t C_TAPE = 0x0841;            // the tapes' face, just off black
static const uint16_t C_ZONE_RED = 0x4800, C_ZONE_GRN = 0x0180, C_ZONE_CYN = 0x0168, C_ZONE_GRY = 0x18E3, C_ZONE_AMB = 0x4980;
static const uint16_t C_BODY = 0x0152, C_AIR = 0x2A8D;
static uint16_t C_DIM_GREY() { return TFT_DARK_GREY; }

/*-------------------------------------------------------------------------------------
  Signatures: a part is redrawn when its text changes
-------------------------------------------------------------------------------------*/
static const uint8_t NPART = 10;
static char     g_sig[NPART][112];
static uint8_t  g_prog = 0xFF;
static bool     g_force = true;
static uint32_t g_liveMs;
static bool     g_liveTick;
static uint8_t  g_entryScale;

void panelInvalidate() { g_force = true; }

static bool part(uint8_t i, const char *sig) {
  if (!g_force && !strcmp(g_sig[i], sig)) return false;
  strncpy(g_sig[i], sig, sizeof g_sig[i] - 1);
  g_sig[i][sizeof g_sig[i] - 1] = 0;
  return true;
}

/*-------------------------------------------------------------------------------------
  Text and drawing helpers
-------------------------------------------------------------------------------------*/
static int16_t W(const ILI9341_t3_font_t *f, const char *s);
// Text kept inside the panel: the 2D engine's blit does not clip, and a run past the
// screen's right edge would wrap onto the next line
static void T(const ILI9341_t3_font_t *f, int16_t x, int16_t y, const char *s, uint16_t fg, uint16_t bg = C_BG) {
  if (!s || !*s) return;
  int16_t w = W(f, s);
  if (x + w > PANEL_X1 - 4) x = PANEL_X1 - 4 - w;
  if (x < 4) x = 4;
  if (y < g_clipY) return;                            // under the verbs' registers (0.11.0)
  textLeft(screenTft(), f, (uint16_t)(x - TEXT_BORDER), (uint16_t)y, 1, f->cap_height, String(s), fg, bg);
}
static int16_t W(const ILI9341_t3_font_t *f, const char *s) { return getFontStringWidth(f, s); }
static void TR(const ILI9341_t3_font_t *f, int16_t xr, int16_t y, const char *s, uint16_t fg, uint16_t bg = C_BG) { T(f, xr - W(f, s), y, s, fg, bg); }
static void TC(const ILI9341_t3_font_t *f, int16_t xc, int16_t y, const char *s, uint16_t fg, uint16_t bg = C_BG) { T(f, xc - W(f, s) / 2, y, s, fg, bg); }
static void clr(int16_t x0, int16_t y0, int16_t x1, int16_t y1) { if (x1 > x0 && y1 > y0) TFT.fillRect(x0, y0, x1 - x0, y1 - y0, C_BG); }
static void dashH(int16_t x0, int16_t x1, int16_t y, uint16_t c) { for (int16_t x = x0; x < x1; x += 10) TFT.drawFastHLine(x, y, x + 5 < x1 ? 5 : x1 - x, c); }
static void dashV(int16_t x, int16_t y0, int16_t y1, uint16_t c) { for (int16_t y = y0; y < y1; y += 8) TFT.drawFastVLine(x, y, y + 4 < y1 ? 4 : y1 - y, c); }
static int16_t clampi(float v, int16_t lo, int16_t hi) { return v < lo ? lo : v > hi ? hi : (int16_t)lrintf(v); }
static float wrap360(float a) { a = fmodf(a, 360.0f); return a < 0 ? a + 360.0f : a; }
static float wrap180(float a) { a = wrap360(a); return a > 180.0f ? a - 360.0f : a; }
static void tri(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
  TFT.fillTriangle((int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1, (int16_t)x2, (int16_t)y2, c);
}
static void vessel(int16_t x, int16_t y, uint16_t c = TFT_YELLOW) {   // the vessel: a triangle, outlined
  tri(x, y - 10, x + 9, y + 7, x - 9, y + 7, c);
  TFT.drawTriangle(x, y - 11, x + 10, y + 8, x - 10, y + 8, TFT_BLACK);
}
static void diamond(int16_t x, int16_t y, int16_t h, uint16_t c) { if (y - h >= g_clipY) drawDiamondMarker(screenTft(), x, y, h, c); }

// "12,300" for the scales and windows
static void fmtNum(float v, uint8_t dec, char *b, size_t n, bool sign = false) {
  char raw[24]; snprintf(raw, sizeof raw, sign ? "%+.*f" : "%.*f", dec, (double)v);
  const char *dot = strchr(raw, '.');
  const char *dig = raw + ((raw[0] == '-' || raw[0] == '+') ? 1 : 0);
  size_t intLen = (size_t)((dot ? dot : raw + strlen(raw)) - dig), o = 0;
  if (dig != raw && o + 1 < n) b[o++] = raw[0];
  for (size_t i = 0; i < intLen && o + 2 < n; i++) { b[o++] = dig[i]; size_t left = intLen - i - 1; if (left && left % 3 == 0) b[o++] = ','; }
  for (const char *p = dot; p && *p && o + 1 < n; p++) b[o++] = *p;
  b[o] = 0;
}
static void fmtClock(float s, char *b, size_t n) {          // T-mm:ss, T-h:mm:ss
  if (!(fabsf(s) < 1.0e7f)) { snprintf(b, n, "---"); return; }
  long t = labs((long)s);
  if (t >= 3600) snprintf(b, n, "T%c%ld:%02ld:%02ld", s < 0 ? '+' : '-', t / 3600, (t / 60) % 60, t % 60);
  else snprintf(b, n, "T%c%02ld:%02ld", s < 0 ? '+' : '-', t / 60, t % 60);
}

/*-------------------------------------------------------------------------------------
  The parts
-------------------------------------------------------------------------------------*/
// The panel's frame and tab
static void frame(const char *title) {
  clr(PANEL_X0 - 4, PANEL_Y0, PANEL_X1 + 8, PANEL_Y1 + 1);
  TFT.drawRect(PANEL_X0, PANEL_Y0 + 2, PANEL_X1 - PANEL_X0, PANEL_Y1 - PANEL_Y0 - 2, C_FRAME);
  int16_t w = W(F16(), title) + 12;
  TFT.fillRect(PANEL_X0, PANEL_Y0 + 2, w, 20, C_FRAME);
  T(F16(), PANEL_X0 + 6, PANEL_Y0 + 4, title, TFT_BLACK, C_FRAME);
}

// A digital window: black, a white frame, the value at its right; a label above
static void window(int16_t x, int16_t y, int16_t w, const char *label, const char *val, uint16_t col) {
  clr(x, y - 18, x + w + 1, y + 29);
  if (label && *label) TC(F12(), x + w / 2, y - 16, label, C_LBL);
  TFT.drawRect(x, y, w, 28, TFT_WHITE);
  TFT.drawRect(x + 1, y + 1, w - 2, 26, TFT_WHITE);
  TR(F20(), x + w - 6, y + 4, val, col);
}

// A bar meter: the frame, the fill, the text at its right end
static void bar(int16_t x, int16_t y, int16_t w, int16_t h, float frac, uint16_t col, const char *txt = nullptr) {
  clr(x, y, x + w + 1, y + h + 1);
  TFT.drawRect(x, y, w, h, C_FRAME);
  if (!(frac >= 0)) frac = 0;
  if (frac > 1) frac = 1;
  int16_t fw = (int16_t)((w - 4) * frac);
  if (fw > 0) TFT.fillRect(x + 2, y + 2, fw, h - 4, col);
  if (txt && *txt) {
    bool inside = fw > W(F12(), txt) + 10 && frac > 0.7f;
    TR(F12(), x + w - 6, y + (h - F12()->cap_height) / 2, txt, inside ? TFT_BLACK : TFT_WHITE, inside ? col : C_BG);
  }
}

// A moving tape. The scale scrolls behind a fixed pointer window at mid height. span is
// the range shown, step the tick spacing, major every so many ticks labelled (in units
// of div: 1000 for km). bug: a target (NAN none), drawn bugCol; limit: below it red.
struct Tape { float span, step; uint8_t major; float div; uint8_t dec; };
static void tape(int16_t x, int16_t y, int16_t w, int16_t h, const char *label, bool ok, float val, const Tape &t,
                 float bug, uint16_t bugCol, float limitBelow, uint8_t valDec, uint16_t valCol) {
  clr(x - 2, y - 20, x + w + 16, y + h + 2);
  TC(F12(), x + w / 2, y - 18, label, C_LBL);
  TFT.fillRect(x, y, w, h, C_TAPE);
  TFT.drawRect(x, y, w, h, C_FRAME);
  const float mid = y + h / 2.0f;
  auto py = [&](float v) { return mid - (v - val) / t.span * h; };
  if (ok) {
    if (!isnan(limitBelow)) {
      float ly = py(limitBelow);
      if (ly < y + h - 1) TFT.fillRect(x + 2, clampi(ly, y + 1, y + h - 1), 6, y + h - 1 - clampi(ly, y + 1, y + h - 1), TFT_RED);
    }
    float v0 = floorf((val - t.span / 2) / t.step) * t.step;
    for (float v = v0; v <= val + t.span / 2 + t.step; v += t.step) {
      float yy = py(v);
      if (yy < y + 3 || yy > y + h - 3) continue;
      long k = lrintf(v / t.step);
      bool maj = (k % t.major) == 0;
      TFT.drawFastHLine(x + w - (maj ? 12 : 6), (int16_t)yy, maj ? 12 : 6, TFT_WHITE);
      if (maj && fabsf(yy - mid) > 18) {
        char b[16]; fmtNum(v / t.div, t.dec, b, sizeof b);
        TR(F12(), x + w - 15, (int16_t)yy - 6, b, C_LBL, C_TAPE);
      }
    }
    if (!isnan(bug)) {
      int16_t by = clampi(py(bug), y + 6, y + h - 6);
      tri(x + w + 1, by, x + w + 13, by - 8, x + w + 13, by + 8, bugCol);
    }
  }
  // the pointer window
  int16_t my = (int16_t)mid;
  TFT.fillRect(x - 2, my - 14, w + 2, 29, C_BG);
  TFT.drawRect(x - 2, my - 14, w + 2, 29, TFT_WHITE);
  tri(x + w, my - 8, x + w + 8, my, x + w, my + 8, TFT_WHITE);
  char b[20];
  if (ok) fmtNum(val / t.div, valDec, b, sizeof b); else snprintf(b, sizeof b, "---");
  TR(F16(), x + w - 4, my - 7, b, ok ? valCol : C_DIM_GREY());
}

// A compass card: turned so the heading is under the lubber line at the top. bug: the
// heading target (cyan), course: a needle (magenta), tgt: the target's bearing (violet)
static void compass(int16_t cx, int16_t cy, int16_t r, bool ok, float hdg, float bug, uint16_t bugCol, float course, float tgt) {
  clr(cx - r - 18, cy - r - 50, cx + r + 19, cy + r + 18);
  TFT.drawCircle(cx, cy, r, C_FRAME);
  TFT.drawCircle(cx, cy, r - 1, C_FRAME);
  if (!ok) hdg = 0;
  for (int a = 0; a < 360; a += 5) {
    float ang = (a - hdg - 90) * (float)M_PI / 180.0f, c = cosf(ang), s = sinf(ang);
    int16_t l = a % 30 == 0 ? 13 : a % 10 == 0 ? 8 : 4;
    TFT.drawLine(cx + (int16_t)(r * c), cy + (int16_t)(r * s), cx + (int16_t)((r - l) * c), cy + (int16_t)((r - l) * s), ok ? TFT_WHITE : C_FRAME);
    if (a % 30 == 0) {
      static const char *const card[] = { "N", "3", "6", "E", "12", "15", "S", "21", "24", "W", "30", "33" };
      const char *t = card[a / 30];
      bool cardinal = a % 90 == 0;
      int16_t tx = cx + (int16_t)((r - 26) * c), ty = cy + (int16_t)((r - 26) * s);
      TC(cardinal ? F16() : F12(), tx, ty - 7, t, cardinal ? TFT_YELLOW : C_LBL);
    }
  }
  auto at = [&](float b, float rr, float &x, float &y) { float a = (b - hdg - 90) * (float)M_PI / 180.0f; x = cx + rr * cosf(a); y = cy + rr * sinf(a); };
  if (ok && !isnan(course)) {
    float x1, y1, x2, y2; at(course, r - 34, x1, y1); at(course + 180, r - 34, x2, y2);
    if (fminf(y1, y2) - 2 >= g_clipY) drawThickLine(screenTft(), (int16_t)x2, (int16_t)y2, (int16_t)x1, (int16_t)y1, 3, TFT_MAGENTA);
    else for (int8_t o = -1; o <= 1; o++) TFT.drawLine((int16_t)x2 + o, (int16_t)y2, (int16_t)x1 + o, (int16_t)y1, TFT_MAGENTA);
    float hx, hy, lx, ly, rx, ry; at(course, r - 22, hx, hy); at(course - 9, r - 38, lx, ly); at(course + 9, r - 38, rx, ry);
    tri(hx, hy, lx, ly, rx, ry, TFT_MAGENTA);
  }
  if (ok && !isnan(tgt)) { float x, y; at(tgt, r - 46, x, y); diamond((int16_t)x, (int16_t)y, 8, TFT_VIOLET); }
  if (ok && !isnan(bug)) {
    float x, y, lx, ly, rx, ry; at(bug, r + 1, x, y); at(bug - 5, r + 13, lx, ly); at(bug + 5, r + 13, rx, ry);
    tri(x, y, lx, ly, rx, ry, bugCol);
  }
  tri(cx, cy - r - 2, cx - 8, cy - r - 15, cx + 8, cy - r - 15, TFT_WHITE);   // the lubber line
  tri(cx, cy - 12, cx - 11, cy + 8, cx, cy + 2, TFT_WHITE);                    // the vessel
  tri(cx, cy - 12, cx + 11, cy + 8, cx, cy + 2, TFT_WHITE);
  char b[8]; if (ok) snprintf(b, sizeof b, "%03d", (int)lrintf(wrap360(hdg)) % 360); else snprintf(b, sizeof b, "---");
  window(cx - 32, cy - r - 46, 64, nullptr, b, ok ? TFT_GREEN : C_DIM_GREY());
}

// An orbit about a body of radius R (m), drawn in its plane with Pe to the right of the
// focus (cx, cy) at sc px per metre. Hyperbolic orbits as their arc out to rmax px.
static void orbitPath(int16_t cx, int16_t cy, double R, double ap, double pe, double sc, uint16_t col, bool dashed, int16_t rmaxPx) {
  double rp = R + pe, ra = R + ap;
  double e = (ap > 0 && ra > rp) ? (ra - rp) / (ra + rp) : (ap < 0 ? 1.5 : 0);
  double p = rp * (1 + e);
  int16_t px = -1, py = 0;
  for (int k = 0; k <= 360; k += 3) {
    double nu = (k - 180) * M_PI / 180.0, den = 1 + e * cos(nu);
    if (den <= 0.02) { px = -1; continue; }
    double r = p / den;
    if (r * sc > rmaxPx) { px = -1; continue; }
    int16_t x = (int16_t)(cx + r * cos(nu) * sc), y = (int16_t)(cy - r * sin(nu) * sc);
    if (px >= 0 && (!dashed || (k / 6) % 2 == 0)) { TFT.drawLine(px, py, x, y, col); if (!dashed) TFT.drawLine(px, py + 1, x, y + 1, col); }
    px = x; py = y;
  }
}
static void orbitPoint(int16_t cx, int16_t cy, double R, double ap, double pe, double sc, double nu, float &x, float &y) {
  double rp = R + pe, ra = R + ap;
  double e = (ap > 0 && ra > rp) ? (ra - rp) / (ra + rp) : (ap < 0 ? 1.5 : 0);
  double r = rp * (1 + e) / (1 + e * cos(nu));
  x = (float)(cx + r * cos(nu) * sc); y = (float)(cy - r * sin(nu) * sc);
}

// A framed plot: the frame, the scale numbers left and below
struct Plot { int16_t x0, y0, x1, y1; float xlo, xhi, ylo, yhi; };
static float PXf(const Plot &p, float x) { return p.x0 + (x - p.xlo) / (p.xhi - p.xlo) * (p.x1 - p.x0); }
static float PYf(const Plot &p, float y) { return p.y1 - (y - p.ylo) / (p.yhi - p.ylo) * (p.y1 - p.y0); }
static int16_t PX(const Plot &p, float x) { return clampi(PXf(p, x), p.x0, p.x1); }
static int16_t PY(const Plot &p, float y) { return clampi(PYf(p, y), p.y0, p.y1); }
static void plotScales(const Plot &p, float xstep, float ystep, float xdiv, float ydiv, const char *xl, const char *yl) {
  for (float v = p.ylo; v <= p.yhi + ystep * 0.01f; v += ystep) {
    int16_t y = PY(p, v);
    TFT.drawFastHLine(p.x0 - 5, y, 5, TFT_WHITE);
    char b[16]; fmtNum(v / ydiv, 0, b, sizeof b); TR(F12(), p.x0 - 8, y - 6, b, C_LBL);
  }
  for (float v = p.xlo; v <= p.xhi + xstep * 0.01f; v += xstep) {
    int16_t x = PX(p, v);
    TFT.drawFastVLine(x, p.y1, 5, TFT_WHITE);
    char b[16]; fmtNum(v / xdiv, 0, b, sizeof b); TC(F12(), x, p.y1 + 8, b, C_LBL);
  }
  if (xl) TC(F12(), (p.x0 + p.x1) / 2, p.y1 + 24, xl, C_LBL);
  if (yl) T(F12(), PANEL_X0 + 6, p.y0 - 18, yl, C_LBL);
}
static float niceUp(float v, float step) { return ceilf(v / step) * step; }
static float niceStep(float span, int n) {
  float raw = span / n, e = powf(10, floorf(log10f(raw))), f = raw / e;
  return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * e;
}

/*-------------------------------------------------------------------------------------
  The trails: altitude, surface speed, Pe and air density once a second (P22, P63),
  P41's range and closure. Cleared on a new vessel or body.
-------------------------------------------------------------------------------------*/
struct TrailPt { float alt, spd, pe, rho, vv, radar; };
static TrailPt  g_tr[TRAIL_N];
static uint16_t g_trN, g_trEvery = 1, g_trSkip;
static uint32_t g_trMs;
static char     g_trKey[48];
struct TgtPt { float r, rd; };
static TgtPt    g_tg[TGT_N];
static uint8_t  g_tgN;

uint16_t panelTrailCount() { return g_trN; }

void panelService() {
  const KspData &k = ksp();
  uint32_t now = millis();
  char key[48]; snprintf(key, sizeof key, "%s|%s|%lu", k.vesselName, k.soi, (unsigned long)k.nameRx);
  bool live = k.connected && k.flightScene;
  if (!live || strcmp(key, g_trKey)) { g_trN = 0; g_trEvery = 1; g_trSkip = 0; g_tgN = 0; snprintf(g_trKey, sizeof g_trKey, "%s", live ? key : ""); }
  if (!live || now - g_trMs < TRAIL_MS) return;
  g_trMs = now;
  if (k.altValid && k.velValid && ++g_trSkip >= g_trEvery) {
    g_trSkip = 0;
    if (g_trN == TRAIL_N) {                            // full: keep every other, sample half as often
      for (uint16_t i = 0; i < TRAIL_N / 2; i++) g_tr[i] = g_tr[2 * i + 1];
      g_trN = TRAIL_N / 2; g_trEvery *= 2;
    }
    g_tr[g_trN++] = { k.altitude, k.surfaceVel, k.apsValid ? k.periapsis : NAN, k.atmoValid ? k.airDensity : 0.0f, k.verticalVel, k.radarAlt };
  }
  if (k.hasTarget && k.tgtValid) {
    if (g_tgN == TGT_N) { memmove(g_tg, g_tg + 1, sizeof g_tg[0] * (TGT_N - 1)); g_tgN--; }
    g_tg[g_tgN++] = { k.tgtDistance, k.tgtClosure };
  } else g_tgN = 0;
}

uint8_t panelChuteState() {
  const KspData &k = ksp();
  return kdcChuteEnvelope(k.atmoValid && k.inAtmo, k.airDensity, k.surfaceVel);
}

/*-------------------------------------------------------------------------------------
  The pages
-------------------------------------------------------------------------------------*/
static bool live() { const KspData &k = ksp(); return k.connected && k.flightScene; }
static bool fresh(uint8_t i) { const ApFrames &f = apFrames(); return f.lastMs[i] && millis() - f.lastMs[i] < 3000; }

// P81 AIRCRAFT: IAS and ALT tapes with the targets, the compass with the HDG bug, V/S and PITCH
static void pageAircraft() {
  const KspData &k = ksp(); const AircraftFrame &a = apFrames().aircraft;
  bool L = live(), fr = a.valid && fresh(1);
  if (part(0, "frame")) frame("INSTRUMENTS");
  char s[112];
  float ias = L && k.airValid ? k.ias : NAN, alt = L && k.altValid ? k.altitude : NAN;
  bool tIas = fr && a.thrMode == HP_THR_IAS, tAlt = fr && a.pitchMode == HP_PITCH_ALT, tHdg = fr && a.latMode == HP_LAT_HDG;
  snprintf(s, sizeof s, "ias|%.0f|%d|%.0f", (double)ias, tIas, (double)a.ias);
  if (part(1, s)) tape(660, 232, 70, 282, "IAS m/s", !isnan(ias), ias, { 120, 10, 2, 1, 0 }, fr ? a.ias : NAN, tIas ? TFT_CYAN : TFT_GREY, NAN, 0, TFT_GREEN);
  snprintf(s, sizeof s, "alt|%.0f|%d|%.0f", (double)(isnan(alt) ? alt : roundf(alt / 5) * 5), tAlt, (double)a.alt);
  if (part(2, s)) tape(920, 232, 76, 282, "ALT m", !isnan(alt), alt, { 2000, 100, 5, 1, 0 }, fr ? a.alt : NAN, tAlt ? TFT_CYAN : TFT_GREY, NAN, 0, TFT_GREEN);
  float hdg = L && k.rotValid ? k.heading : NAN;
  snprintf(s, sizeof s, "hdg|%.0f|%d|%.0f", (double)hdg, tHdg, (double)a.hdg);
  if (part(3, s)) compass(828, 426, 74, !isnan(hdg), hdg, fr ? a.hdg : NAN, tHdg ? TFT_CYAN : TFT_GREY, NAN, NAN);
  char b[16];
  if (L && k.velValid) fmtNum(k.verticalVel, 0, b, sizeof b, true); else snprintf(b, sizeof b, "---");
  snprintf(s, sizeof s, "vs|%s", b);
  if (part(4, s)) window(752, 214, 70, "V/S m/s", b, L && k.velValid ? TFT_GREEN : C_DIM_GREY());
  if (L && k.rotValid) fmtNum(k.pitch, 1, b, sizeof b, true); else snprintf(b, sizeof b, "---");
  snprintf(s, sizeof s, "pt|%s", b);
  if (part(5, s)) window(836, 214, 70, "PITCH", b, L && k.rotValid ? TFT_GREEN : C_DIM_GREY());
  if (part(6, "key")) { T(F12(), 658, 526, "cyan: target engaged", TFT_CYAN); TR(F12(), 1008, 526, "green: now", TFT_GREEN); }
}

// OPS 12 SPACEPLANE (0.18.0, E-45; Expansion_Autopilot_Modes.md §7.7): altitude against speed,
// with the RUN Q line (q = ½ρv², Kerbin's air as ρ = 1.225 e^(−h / 5,600 m), a guide), RUN ALT
// and SW SPEED, the track so far; the phase and loop; the acceleration against FADE; the skin
// temperature against the 80 % and 90 % marks
static float g_spTrkV[60], g_spTrkH[60];
static uint8_t g_spTrkN; static uint32_t g_spTrkMs;
static void pageSpaceplane() {
  const KspData &k = ksp(); const SpFrame &p = apFrames().sp; const AscentFrame &a = apFrames().ascent;
  const bool L = live(), fr = apfSpFresh();
  const bool on = a.valid && (a.flags & ASC_ARMED) && ascSpaceplane(a.prof);
  if (part(0, "frame")) frame("INSTRUMENTS");
  const float v = L && k.velValid ? k.surfaceVel : NAN, h = L && k.altValid ? k.altitude : NAN;
  const uint32_t now = millis();
  if (!isnan(v) && !isnan(h) && on && now - g_spTrkMs >= 2000) {
    g_spTrkMs = now;
    if (g_spTrkN == 60) { memmove(g_spTrkV, g_spTrkV + 1, 59 * sizeof(float)); memmove(g_spTrkH, g_spTrkH + 1, 59 * sizeof(float)); g_spTrkN--; }
    g_spTrkV[g_spTrkN] = v; g_spTrkH[g_spTrkN] = h; g_spTrkN++;
  }
  if (!on && !L) g_spTrkN = 0;
  char s[112], b[32];
  const float runQ = fr ? p.runQ : 40, runAlt = fr ? p.runAlt : NAN, sw = fr ? p.swSpeed : NAN;
  snprintf(s, sizeof s, "pl|%d|%.0f|%.0f|%.0f|%u|%.0f|%.0f", fr, (double)runQ, (double)runAlt, (double)sw, g_spTrkN,
           (double)(isnan(v) ? -1 : roundf(v / 20)), (double)(isnan(h) ? -1 : roundf(h / 200)));
  if (part(1, s)) {
    Plot pl = { 698, 196, 900, 390, 0, 2400, 0, 40000 };
    clr(652, 176, 914, 428);
    TFT.drawRect(pl.x0, pl.y0, pl.x1 - pl.x0 + 1, pl.y1 - pl.y0 + 1, C_FRAME);
    plotScales(pl, 800, 10000, 1, 1000, "SPEED m/s", "ALT km");
    int16_t px = -1, py = 0;                            // the RUN Q line
    for (float vv = 150; vv <= 2400; vv += 25) {
      float hh = 5600.0f * logf(1.225f * vv * vv / (2000.0f * runQ));
      if (hh < 0 || hh > 40000) { px = -1; continue; }
      int16_t x = PX(pl, vv), y = PY(pl, hh);
      if (px >= 0 && ((int)vv / 25) % 2) TFT.drawLine(px, py, x, y, TFT_ORANGE);
      px = x; py = y;
    }
    snprintf(b, sizeof b, "RUN Q %.0f kPa", (double)runQ); TR(F12(), pl.x1 - 4, pl.y1 - 18, b, TFT_ORANGE);
    if (!isnan(runAlt)) { dashH(pl.x0 + 1, pl.x1, PY(pl, runAlt), TFT_CYAN); T(F12(), pl.x0 + 4, PY(pl, runAlt) - 15, "RUN ALT", TFT_CYAN); }
    if (!isnan(sw)) { dashV(PX(pl, sw), pl.y0 + 1, pl.y1, TFT_LIGHT_GREY); TC(F12(), PX(pl, sw), pl.y0 + 4, "SW", TFT_LIGHT_GREY); }
    px = -1;
    for (uint8_t i = 0; i < g_spTrkN; i++) {
      int16_t x = PX(pl, g_spTrkV[i]), y = PY(pl, g_spTrkH[i]);
      if (px >= 0) { TFT.drawLine(px, py, x, y, TFT_GREEN); TFT.drawLine(px, py - 1, x, y - 1, TFT_GREEN); }
      px = x; py = y;
    }
    if (!isnan(v) && !isnan(h)) vessel(PX(pl, v), PY(pl, h));
  }
  const float q = fr ? p.q : NAN;
  snprintf(s, sizeof s, "ph|%d|%u|%u|%.0f", on, on ? a.phase : 0, on ? a.prof : 0, (double)q);
  if (part(2, s)) {
    clr(920, 176, PANEL_X1 - 1, 340);
    static const char *const LOOP[] = { "AIR", "BLEND", "ROCKET", "?" };
    T(F12(), 924, 182, "PHASE", C_LBL);
    T(F16(), 924, 198, on ? apfAscentPhaseName(a.phase) : "---", on ? TFT_GREEN : C_DIM_GREY());
    T(F12(), 924, 230, "LOOP", C_LBL);
    T(F16(), 924, 246, on ? LOOP[(a.prof >> 1) & 3] : "---", on ? TFT_WHITE : C_DIM_GREY());
    T(F12(), 924, 278, "q", C_LBL);
    if (isnan(q)) snprintf(b, sizeof b, "---"); else snprintf(b, sizeof b, "%.0f kPa", (double)q);
    T(F16(), 924, 294, b, isnan(q) ? C_DIM_GREY() : TFT_WHITE);
  }
  const float acc = fr ? p.accel : NAN, fade = fr ? p.fade : NAN;
  snprintf(s, sizeof s, "ac|%.1f|%.1f", (double)acc, (double)fade);
  if (part(3, s)) {
    clr(652, 432, PANEL_X1 - 1, 470);
    T(F12(), 660, 438, "ACCEL", C_LBL);
    if (isnan(acc)) snprintf(b, sizeof b, "---"); else snprintf(b, sizeof b, "%.1f m/s2", (double)acc);
    bar(740, 434, 266, 20, isnan(acc) ? 0 : fmaxf(0, acc) / 20.0f, !isnan(fade) && acc < fade ? TFT_ORANGE : TFT_GREEN, b);
    if (!isnan(fade)) TFT.drawFastVLine(742 + (int16_t)(262 * fade / 20.0f), 430, 28, TFT_ORANGE);
  }
  const float skin = fr ? p.skin : NAN;
  snprintf(s, sizeof s, "sk|%.2f", (double)skin);
  if (part(4, s)) {
    clr(652, 476, PANEL_X1 - 1, 520);
    T(F12(), 660, 482, "SKIN", C_LBL);
    if (isnan(skin)) snprintf(b, sizeof b, "---"); else snprintf(b, sizeof b, "%.0f %%", (double)(skin * 100));
    bar(740, 480, 266, 18, isnan(skin) ? 0 : skin, skin > 0.9f ? TFT_RED : skin > 0.8f ? TFT_ORANGE : TFT_GREEN, b);
    for (int i = 0; i < 2; i++) {                      // the 80 % and 90 % marks, above and below the bar
      int16_t x = 742 + (int16_t)(262 * (i ? 0.9f : 0.8f)); uint16_t c = i ? TFT_RED : TFT_ORANGE;
      TFT.drawFastVLine(x, 474, 6, c); TFT.drawFastVLine(x, 498, 6, c);
    }
  }
}

// P82 TAKEOFF & LANDING (0.17.0, E-35, E-34; Expansion_Autopilot_Modes.md §6.7, §8.8): the runway
// from above, threshold left, with the vessel on it (along and across, from the 0xA2 frame); the
// slope from the side with the slope error; TOGA's and LAND's phases; IAS against VR
static void pageTakeoff() {
  const KspData &k = ksp(); const TlFrame &t = apFrames().tl;
  const bool L = live(), fr = apfTlFresh();
  if (part(0, "frame")) frame("INSTRUMENTS");
  char s[112], b[24];
  const bool land = fr && t.land != LD_OFF;
  snprintf(s, sizeof s, "rwy|%d|%d|%.0f|%.0f|%.0f", fr, land, (double)t.along, (double)t.cross, (double)t.rwy);
  if (part(1, s)) {
    clr(652, 176, PANEL_X1 - 1, 330);
    T(F12(), 660, 180, "RUNWAY", C_LBL);
    if (fr) { snprintf(b, sizeof b, "RWY %02d", (int)lrintf(t.rwy / 10.0f) % 36); TR(F12(), 1008, 180, b, TFT_CYAN); }
    const int16_t thx = 800, cy = 258, rw = 196;                 // the threshold, the centreline, the runway's length in px
    TFT.drawRect(thx, cy - 14, rw, 28, C_FRAME);
    for (int16_t x = thx + 8; x < thx + rw - 12; x += 24) TFT.drawFastHLine(x, cy, 12, C_DIM_GREY());
    TFT.drawFastHLine(668, cy, thx - 668, TFT_DARK_GREY);         // the extended centreline
    T(F12(), thx - 6, cy + 20, "THR", C_DIM_GREY(), C_BG);
    if (land) {
      // before the threshold: 0..10 km over 132 px, log-ish (square root); on the runway 2,500 m over its length
      float a = t.along, x;
      if (a < 0) x = thx - 132.0f * sqrtf(fminf(-a, 10000.0f) / 10000.0f);
      else       x = thx + rw * fminf(a, 2500.0f) / 2500.0f;
      float y = cy + fmaxf(-50.0f, fminf(50.0f, t.cross * 0.5f));  // 2 m a pixel, 100 m at most
      TFT.fillCircle((int16_t)x, (int16_t)y, 5, fabsf(t.cross) > 20.0f ? TFT_ORANGE : TFT_GREEN);
      fmtNum(-a, 0, b, sizeof b); char c[40]; snprintf(c, sizeof c, "%s m to go  %+.0f m %s", b, (double)fabsf(t.cross), t.cross >= 0 ? "R" : "L");
      T(F12(), 660, 304, c, TFT_WHITE);
    }
  }
  snprintf(s, sizeof s, "gs|%d|%d|%.1f", fr, land, (double)t.slopeErr);
  if (part(2, s)) {
    clr(652, 334, 820, 470);
    T(F12(), 660, 338, "SLOPE", C_LBL);
    const int16_t x0 = 668, y0 = 456, x1 = 812, y1 = 372;           // the slope, threshold bottom right
    TFT.drawFastHLine(x0, y0, x1 - x0 + 4, C_FRAME);
    TFT.drawLine(x1, y0, x0, y1 + 20, TFT_DARK_GREY);
    if (land && t.land == LD_APPROACH) {
      float e = fmaxf(-2.0f, fminf(2.0f, t.slopeErr));                 // ±2 deg over ±30 px
      int16_t yy = (int16_t)(y1 + 50 - e * 15.0f);
      TFT.fillCircle(740, yy, 5, fabsf(t.slopeErr) > 1.0f ? TFT_ORANGE : TFT_GREEN);
      snprintf(b, sizeof b, "%+.1f\xB0", (double)t.slopeErr);
      T(F16(), 760, 338, b, fabsf(t.slopeErr) > 1.0f ? TFT_ORANGE : TFT_WHITE);
    }
  }
  snprintf(s, sizeof s, "ph|%d|%u|%u|%d|%u", fr, t.toga, t.land, t.unstable, t.item);
  if (part(3, s)) {
    clr(828, 334, PANEL_X1 - 1, 470);
    static const char *const TG[] = { "OFF", "ROLL", "ROTATE", "CLIMB", "HANDOVER" };
    static const char *const LD[] = { "OFF", "APPROACH", "FLARE", "ROLLOUT", "DONE" };
    static const char *const US[] = { "", "CENTRELINE", "SLOPE", "SINK", "SPEED", "GEAR" };
    T(F12(), 836, 338, "TOGA", C_LBL);
    T(F16(), 836, 354, fr ? TG[t.toga < 5 ? t.toga : 0] : "---", fr && t.toga ? TFT_GREEN : C_DIM_GREY());
    T(F12(), 836, 384, "LAND", C_LBL);
    T(F16(), 836, 400, fr ? LD[t.land < 5 ? t.land : 0] : "---", fr && t.land ? TFT_GREEN : C_DIM_GREY());
    if (fr && t.unstable) { snprintf(b, sizeof b, "UNSTABLE %s", US[t.item < 6 ? t.item : 0]); T(F12(), 836, 432, b, TFT_ORANGE); }
  }
  float ias = L && k.airValid ? k.ias : NAN;
  snprintf(s, sizeof s, "ias|%.0f|%.0f", (double)ias, (double)t.vr);
  if (part(4, s)) {
    clr(652, 476, PANEL_X1 - 1, 520);
    T(F12(), 660, 482, "IAS / VR", C_LBL);
    float full = fr && t.vr > 0 ? t.vr * 1.5f : 120.0f;
    if (isnan(ias)) snprintf(b, sizeof b, "---"); else snprintf(b, sizeof b, "%.0f m/s", (double)ias);
    bar(740, 480, 266, 18, isnan(ias) ? 0 : ias / full, fr && ias >= t.vr ? TFT_GREEN : TFT_CYAN, b);
    if (fr) TFT.drawFastVLine(742 + (int16_t)(262 * t.vr / full), 476, 26, TFT_ORANGE);
  }
}

// P91 ROVER: the speed tape with CRUISE, the compass with HDG and the target, PITCH and ROLL against the limits
static void pageRover() {
  const KspData &k = ksp(); const RoverFrame &rv = apFrames().rover;
  bool L = live(), fr = rv.valid && fresh(2);
  if (part(0, "frame")) frame("INSTRUMENTS");
  char s[112];
  float spd = L && k.velValid ? k.surfaceVel : NAN;
  bool tC = fr && (rv.flags & ROV_CRUISE), tH = fr && (rv.flags & ROV_RHDG);
  snprintf(s, sizeof s, "spd|%.1f|%d|%.1f", (double)spd, tC, (double)rv.cruise);
  if (part(1, s)) tape(660, 232, 70, 282, "SPD m/s", !isnan(spd), spd, { 20, 1, 4, 1, 0 }, fr ? rv.cruise : NAN, tC ? TFT_CYAN : TFT_GREY, NAN, 1, TFT_GREEN);
  float hdg = L && k.rotValid ? k.heading : NAN, tg = L && k.hasTarget && k.tgtValid ? k.tgtHeading : NAN;
  snprintf(s, sizeof s, "hdg|%.0f|%d|%.0f|%.0f", (double)hdg, tH, (double)rv.hdg, (double)tg);
  if (part(2, s)) compass(860, 380, 92, !isnan(hdg), hdg, fr ? rv.hdg : NAN, tH ? TFT_CYAN : TFT_GREY, NAN, tg);
  float lim[2] = { fr ? rv.maxSlope : NAN, fr ? rv.maxRoll : NAN };
  float now[2] = { L && k.rotValid ? fabsf(k.pitch) : NAN, L && k.rotValid ? fabsf(k.roll) : NAN };
  for (int i = 0; i < 2; i++) {
    snprintf(s, sizeof s, "lim%d|%.0f|%.0f", i, (double)now[i], (double)lim[i]);
    if (!part((uint8_t)(3 + i), s)) continue;
    int16_t y = 498 + i * 22;
    clr(744, y - 2, PANEL_X1 - 1, y + 20);
    T(F12(), 748, y + 3, i ? "ROLL" : "PITCH", C_LBL);
    float full = !isnan(lim[i]) && lim[i] > 0 ? lim[i] * 1.25f : 40.0f;
    char b[16]; if (isnan(now[i])) snprintf(b, sizeof b, "---"); else snprintf(b, sizeof b, "%.0f\xB0", (double)now[i]);
    uint16_t c = !isnan(lim[i]) && now[i] > lim[i] ? TFT_RED : !isnan(lim[i]) && now[i] > 0.8f * lim[i] ? TFT_ORANGE : TFT_GREEN;
    bar(800, y, 206, 18, isnan(now[i]) ? 0 : now[i] / full, c, b);
    if (!isnan(lim[i])) TFT.drawFastVLine(802 + (int16_t)(202 * lim[i] / full), y - 2, 22, TFT_ORANGE);
  }
  snprintf(s, sizeof s, "tg|%d|%.0f", !isnan(tg), (double)(L && k.tgtValid ? k.tgtDistance : 0));
  if (part(6, s)) {
    clr(744, 182, PANEL_X1 - 1, 198);
    if (!isnan(tg)) { char b[40], d[16]; fmtNum(k.tgtDistance, 0, d, sizeof d); snprintf(b, sizeof b, "violet: target %s m", d); TR(F12(), 1008, 184, b, TFT_VIOLET); }
  }
}

// P63 LANDING: radar altitude and V/S tapes, and V/S against radar altitude with the 1 g stop curve
// TGT's plan view (0.15.0, E-36; Expansion_Autopilot_Modes.md §10.6), north up: the aim at
// the centre with its 3 m and 10 m rings, the vessel on the target's bearing at the
// master's distance to the aim, its sideways velocity, BESIDE's target beyond the aim,
// and the lean against TILT (20, the master's default)
static void tgtPlan(const KspData &k, const LandingFrame &l, bool L) {
  const float D2R = 0.0174532925f;
  char s[112];
  float d = l.tgtDist;
  float brg = L && k.tgtValid && k.hasTarget ? k.tgtHeading : NAN;
  float vh = L && k.velValid && k.rotValid ? k.surfaceVel * cosf(k.srfVelPitch * D2R) : NAN;
  float vhd = L && k.rotValid ? k.srfVelHeading : NAN;
  static const float RANGES[] = { 15, 30, 60, 150, 300, 600, 1500, 3000, 6000, 15000 };
  float R = RANGES[9];
  for (float r : RANGES) if (d * 1.2f <= r) { R = r; break; }
  snprintf(s, sizeof s, "tp|%.0f|%.0f|%.0f|%.1f|%.0f|%.1f|%u", (double)R, (double)(d < 100 ? d * 2 : d / 5), (double)brg,
           (double)vh, (double)vhd, (double)l.tgtTilt, l.tgt);
  if (!part(3, s)) return;
  clr(836, 180, PANEL_X1 - 1, 530);
  TC(F12(), 934, 196, "TGT PLAN", C_LBL);
  const int16_t cx = 930, cy = 322, Rp = 82;
  TFT.drawCircle(cx, cy, Rp, C_FRAME);
  TC(F12(), cx, cy - Rp - 16, "N", C_LBL);
  for (float ring : { 3.0f, 10.0f }) {
    int16_t r = (int16_t)(ring / R * Rp);
    if (r >= 3) TFT.drawCircle(cx, cy, r, TFT_DARK_GREEN);
  }
  TFT.drawFastHLine(cx - 8, cy, 17, TFT_CYAN); TFT.drawFastVLine(cx, cy - 8, 17, TFT_CYAN);
  bool over = l.tgt & LT_OVER;
  if (!isnan(brg)) {
    const float sb = sinf(brg * D2R), cb = cosf(brg * D2R), dp = fminf(d / R, 1.0f) * Rp;
    int16_t vx = (int16_t)(cx - sb * dp), vy = (int16_t)(cy + cb * dp);
    if (l.tgt & LT_BESIDE) {
      int16_t tx = (int16_t)(cx + sb * fminf(25 / R, 1.0f) * Rp), ty = (int16_t)(cy - cb * fminf(25 / R, 1.0f) * Rp);
      TFT.fillRect(tx - 4, ty - 4, 9, 9, TFT_ORANGE);
    }
    if (!isnan(vh) && !isnan(vhd) && vh > 0.05f) {
      float len = fminf(vh / 10.0f, 1.0f) * 50.0f;
      int16_t ex = (int16_t)(vx + sinf(vhd * D2R) * len), ey = (int16_t)(vy - cosf(vhd * D2R) * len);
      TFT.drawLine(vx, vy, ex, ey, TFT_YELLOW);
      TFT.fillCircle(ex, ey, 3, TFT_YELLOW);
    }
    TFT.fillCircle(vx, vy, 6, over ? TFT_GREEN : TFT_WHITE);
  }
  char b[24];
  fmtNum(R, 0, b, sizeof b); strcat(b, " m"); TR(F12(), PANEL_X1 - 6, cy + Rp - 12, b, C_LBL);
  if (isnan(brg)) snprintf(s, sizeof s, "%.0f m", (double)d);
  else snprintf(s, sizeof s, "%.0f m  %03d", (double)d, (int)lrintf(wrap360(brg)) % 360);
  TC(F16(), cx, 418, s, TFT_GREEN);
  T(F12(), 848, 452, "TILT", C_LBL);
  snprintf(b, sizeof b, "%.0f\xC2\xB0", (double)l.tgtTilt);
  bar(890, 448, 118, 20, l.tgtTilt / 20.0f, l.tgtTilt > 19.5f ? TFT_ORANGE : TFT_GREEN, b);
  const char *w = over ? "OVER" : (l.tgt & LT_FAR) ? "FAR" : (l.tgt & LT_WAIT) ? "WAIT" : (l.tgt & LT_BESIDE) ? "BESIDE" : "ON";
  uint16_t wc = over ? TFT_GREEN : ((l.tgt & (LT_FAR | LT_WAIT)) ? TFT_ORANGE : TFT_CYAN);
  TC(F16(), cx, 488, w, wc);
}

static void pageLanding() {
  const KspData &k = ksp(); const LandingFrame &l = apFrames().landing;
  bool L = live(), fr = l.valid && fresh(4);
  if (part(0, "frame")) frame("DESCENT");
  char s[112];
  float h = L && k.altValid ? k.radarAlt : NAN, vv = L && k.velValid ? k.verticalVel : NAN;
  bool eng = fr && (l.flags & LND_ENGAGED);
  float hb = eng && l.mode == LP_MODE_HOVR ? l.hovrAlt : NAN, vb = eng && l.mode == LP_MODE_DESC ? -fabsf(l.descRate) : NAN;
  // 0.14.0 (E-39): MAIN AT and GEAR AT as bugs on the left of the radar tape, cyan while armed, grey when not
  uint8_t lo = fr ? l.opts : 0;
  float mainAt = fr && l.mainAt > 0 ? l.mainAt : NAN, gearAt = fr && l.gearAt > 0 ? l.gearAt : NAN;
  snprintf(s, sizeof s, "h|%.0f|%.0f|%u|%.0f|%.0f", (double)h, (double)hb, lo, (double)mainAt, (double)gearAt);
  if (part(1, s)) {
    tape(658, 232, 68, 282, "RADAR m", !isnan(h), h, { 400, 25, 4, 1, 0 }, hb, TFT_CYAN, NAN, 0, TFT_GREEN);
    auto bugL = [&](float at, bool armed, const char *t) {
      if (isnan(at) || isnan(h) || fabsf(at - h) > 200) return;          // the tape shows 400 m
      int16_t by = (int16_t)(232 + 141 - (at - h) / 400.0f * 282);
      if (by < 238 || by > 508 || fabsf(by - (232 + 141)) < 18) return;   // not under the pointer window
      uint16_t c = armed ? TFT_CYAN : C_DIM_GREY();
      tri(660, by - 7, 660, by + 7, 671, by, c);       // inside the tape's left edge, clear of its scale
      T(F12(), 674, by - 6, t, c, C_TAPE);
    };
    bugL(mainAt, lo & LO_CHUTE_ARMED, "M");
    bugL(gearAt, lo & LO_GEAR_ARMED, "G");
  }
  // the chute: the envelope's colour, and what AUTO CHUTE / GEAR are doing
  uint8_t env = L ? panelChuteState() : (uint8_t)KDC_CHUTE_OFF;
  snprintf(s, sizeof s, "c|%u|%u", env, lo);
  if (part(4, s)) {
    clr(640, 518, 836, 544);
    const char *et = env == KDC_CHUTE_GREEN ? "CHUTE OK" : env == KDC_CHUTE_YELLOW ? "DROGUE ONLY" : env == KDC_CHUTE_RED ? "CHUTE FAST" : "NO AIR";
    uint16_t ec = env == KDC_CHUTE_GREEN ? TFT_GREEN : env == KDC_CHUTE_YELLOW ? TFT_ORANGE : env == KDC_CHUTE_RED ? TFT_RED : C_LBL;
    T(F12(), 656, 524, et, ec);
    char a[32] = "";
    if (lo & LO_CHUTE_ARMED) strcat(a, (lo & LO_CHUTE_SAFE) ? "CHUTE SAFE " : (lo & LO_DROGUE_FIRED) ? "DROGUE OUT " : "A-CHUTE ");
    if (lo & LO_GEAR_ARMED) strcat(a, "A-GEAR");
    if (a[0]) T(F12(), 748, 524, a, (lo & LO_CHUTE_SAFE) ? TFT_ORANGE : TFT_CYAN);
  }
  float g = progSurfaceGravity(k.soi);
  float lim = (!isnan(h) && g > 0) ? -sqrtf(2 * g * fmaxf(h, 0)) : NAN;   // the 1 g stop: faster than this is red
  snprintf(s, sizeof s, "vv|%.1f|%.1f|%.0f", (double)vv, (double)vb, (double)lim);
  if (part(2, s)) tape(754, 232, 62, 282, "V/S m/s", !isnan(vv), vv, { 40, 2.5f, 4, 1, 0 }, vb, TFT_CYAN, lim, 1, TFT_GREEN);
  if (!g_liveTick && !g_force) return;
  if (fr && (l.tgt & LT_ON)) { tgtPlan(k, l, L); return; }   // TGT (0.15.0): the plan view in the plot's place
  // the plot
  float hmax = 100;
  for (uint16_t i = 0; i < g_trN; i++) if (g_tr[i].vv < 0 && g_tr[i].radar < 5000) hmax = fmaxf(hmax, g_tr[i].radar);
  if (!isnan(h)) hmax = fmaxf(hmax, h * 1.2f);
  hmax = niceUp(fminf(hmax, 5000), niceStep(hmax, 4));
  float vmax = g > 0 ? niceUp(sqrtf(2 * g * hmax) * 1.15f, 10) : 100;
  snprintf(s, sizeof s, "pl|%.0f|%.0f|%u|%.0f|%.1f", (double)hmax, (double)vmax, g_trN, (double)h, (double)vv);
  if (!part(3, s)) return;
  Plot p = { 862, 214, 1006, 500, 0, vmax, 0, hmax };
  clr(836, 180, PANEL_X1 - 1, 530);
  TC(F12(), 934, 196, "1 g STOP", C_LBL);
  TFT.drawRect(p.x0, p.y0, p.x1 - p.x0 + 1, p.y1 - p.y0 + 1, C_FRAME);
  char b[16];
  fmtNum(hmax, 0, b, sizeof b); T(F12(), p.x0 + 4, p.y0 + 4, b, C_LBL);
  fmtNum(vmax, 0, b, sizeof b); strcat(b, " m/s"); TR(F12(), p.x1 - 2, p.y1 + 6, b, C_LBL);
  if (g > 0) {
    int16_t px = -1, py = 0;
    for (int i = 0; i <= 40; i++) {
      float hh = hmax * i / 40, v = sqrtf(2 * g * hh);
      int16_t x = PX(p, v), y = PY(p, hh);
      if (px >= 0 && i % 2 == 0) TFT.drawLine(px, py, x, y, TFT_ORANGE);
      px = x; py = y;
    }
  }
  int16_t px = -1, py = 0;
  for (uint16_t i = 0; i < g_trN; i++) {
    if (!(g_tr[i].vv < 0) || g_tr[i].radar > hmax) { px = -1; continue; }
    int16_t x = PX(p, -g_tr[i].vv), y = PY(p, g_tr[i].radar);
    if (px >= 0) TFT.drawLine(px, py, x, y, TFT_DARK_GREEN);
    px = x; py = y;
  }
  if (!isnan(h) && !isnan(vv) && h <= hmax) TFT.fillCircle(PX(p, fmaxf(-vv, 0)), PY(p, h), 6, TFT_GREEN);
  T(F12(), p.x0 + 4, p.y1 - 16, "orange: 1 g stop", TFT_ORANGE);
}

// P11 with WINDOW on, before the launch (0.16.0, E-37; Expansion_Autopilot_Modes.md §9.7): a
// small globe, the equator and the target's plane at its inclination, the launch heading from
// the site; the countdown, the side and azimuth, PHASE's angle and its error
static void windowView(const AscentFrame &a) {
  const WindowFrame &w = apFrames().window;
  const bool fr = apfWindowFresh(), ok = fr && (w.flags & LWF_VALID), wait = a.phase == AP_PHASE_WAIT && (a.flags & ASC_ARMED);
  char s[112];
  snprintf(s, sizeof s, "win|%d|%d|%.0f|%.0f|%.1f|%.1f|%u|%u", ok, wait, ok ? (double)(wait ? a.dynPressure : w.tWindow) : 0.0,
           (double)w.azimuth, (double)w.inc, (double)w.angleAt, w.flags, a.flags);
  if (!part(5, s)) return;
  clr(652, 176, 914, 428);
  const int16_t cx = 730, cy = 300, r = 70;
  TFT.drawCircle(cx, cy, r, C_FRAME); TFT.drawCircle(cx, cy, r - 1, C_FRAME);
  TFT.drawFastHLine(cx - r, cy, 2 * r, C_DIM_GREY());
  T(F12(), cx - r + 8, cy + 4, "EQUATOR", C_DIM_GREY(), C_BG);
  if (ok) {
    float i = w.inc * 0.0174533f, dx = cosf(i) * r, dy = sinf(i) * r;
    TFT.drawLine(cx - dx, cy + dy, cx + dx, cy - dy, TFT_CYAN);
    float az = w.azimuth * 0.0174533f;
    TFT.drawLine(cx, cy, cx + sinf(az) * (r - 14), cy - cosf(az) * (r - 14), TFT_GREEN);
    tri(cx + sinf(az) * r, cy - cosf(az) * r, cx + sinf(az - 0.25f) * (r - 16), cy - cosf(az - 0.25f) * (r - 16),
        cx + sinf(az + 0.25f) * (r - 16), cy - cosf(az + 0.25f) * (r - 16), TFT_GREEN);
  }
  TFT.fillCircle(cx, cy, 4, TFT_YELLOW);
  char b[24];
  T(F12(), 820, 196, wait ? "LAUNCH" : "WINDOW", C_LBL);
  if (ok) fmtClock(wait ? a.dynPressure : w.tWindow, b, sizeof b); else snprintf(b, sizeof b, "---");
  T(F20(), 820, 214, b, (w.flags & LWF_LATE) ? TFT_RED : wait ? TFT_GREEN : TFT_WHITE);
  T(F12(), 820, 252, "AT", C_LBL);
  if (ok) snprintf(b, sizeof b, "%s %03d", (w.flags & LWF_DN) ? "DN" : "AN", (int)lrintf(w.azimuth) % 360); else snprintf(b, sizeof b, "---");
  T(F16(), 820, 268, b, w.side != LW_AUTO && ok ? TFT_ORANGE : TFT_WHITE);
  T(F12(), 820, 298, "INC", C_LBL);
  if (ok) snprintf(b, sizeof b, "%.1f", (double)w.inc); else snprintf(b, sizeof b, "---");
  T(F16(), 820, 314, b, TFT_CYAN);
  if (w.flags & LWF_PHASE) {
    T(F12(), 820, 344, "TGT AHEAD", C_LBL);
    if (ok) snprintf(b, sizeof b, "%+.0f (%+.0f)", (double)w.angleAt, (double)w.phaseErr); else snprintf(b, sizeof b, "---");
    T(F16(), 820, 360, b, (w.flags & LWF_NOPHASE) ? TFT_ORANGE : TFT_WHITE);
  }
  const char *note = (w.flags & LWF_LATE) ? "LATE" : (w.flags & LWF_NOPASS) ? "NO PASS" : (w.flags & LWF_NOPHASE) ? "NO PHASE" :
                     (w.flags & LWF_ANYTIME) ? "ANY TIME" : nullptr;
  if (note) {
    TC(F16(), cx, cy + r + 14, note, (w.flags & LWF_LATE) ? TFT_RED : TFT_ORANGE);
    if ((w.flags & LWF_NOPASS) && ok) { snprintf(b, sizeof b, "%.1f deg left", (double)w.leftover); TC(F12(), cx, cy + r + 36, b, TFT_ORANGE); }
  }
}

// P11 ASCENT: the climb so far against downrange with TGT Ap, the Ap tape, g against MAX-G
static void pageAscent() {
  const KspData &k = ksp(); const AscentFrame &a = apFrames().ascent;
  bool L = live(), fr = a.valid && fresh(0);
  if (part(0, "frame")) frame("ASCENT");
  char s[112];
  float ap = L && k.apsValid ? k.apoapsis : NAN;
  snprintf(s, sizeof s, "ap|%.0f|%.0f", (double)(isnan(ap) ? ap : roundf(ap / 100) * 100), (double)(fr ? a.targetAp : -1));
  if (part(1, s)) tape(930, 232, 74, 282, "Ap km", !isnan(ap), ap, { 40000, 2500, 4, 1000, 0 }, fr ? a.targetAp : NAN, TFT_CYAN, NAN, 0, TFT_GREEN);
  float gg = L && k.airValid ? k.gForce : NAN, mg = fr ? a.maxG : NAN;
  snprintf(s, sizeof s, "g|%.1f|%.1f", (double)gg, (double)mg);
  if (part(2, s)) {
    clr(656, 430, 912, 476);
    T(F12(), 660, 438, "G", C_LBL);
    float full = !isnan(mg) && mg > 0 ? mg * 1.33f : 4;
    char b[12]; if (isnan(gg)) snprintf(b, sizeof b, "---"); else snprintf(b, sizeof b, "%.1f", (double)gg);
    bar(678, 434, 222, 20, isnan(gg) ? 0 : gg / full, !isnan(mg) && gg > mg ? TFT_RED : TFT_GREEN, b);
    if (!isnan(mg)) {
      int16_t x = 680 + (int16_t)(218 * mg / full);
      TFT.drawFastVLine(x, 430, 28, TFT_ORANGE);
      char m[16]; snprintf(m, sizeof m, "MAX-G %.1f", (double)mg); T(F12(), x - 40, 462, m, TFT_ORANGE);
    }
  }
  char b[16];
  if (L && k.rotValid) fmtNum(k.pitch, 0, b, sizeof b, true); else snprintf(b, sizeof b, "---");
  snprintf(s, sizeof s, "p|%s", b);
  if (part(3, s)) { window(660, 496, 84, nullptr, b, L && k.rotValid ? TFT_GREEN : C_DIM_GREY()); T(F12(), 752, 504, "PITCH", C_LBL); }
  if (L && k.rotValid) snprintf(b, sizeof b, "%03d", (int)lrintf(wrap360(k.heading)) % 360); else snprintf(b, sizeof b, "---");
  snprintf(s, sizeof s, "h|%s", b);
  if (part(4, s)) { window(800, 496, 70, nullptr, b, L && k.rotValid ? TFT_GREEN : C_DIM_GREY()); T(F12(), 876, 504, "HDG", C_LBL); }
  if (!g_liveTick && !g_force) return;
  uint16_t n; const RecPoint *pt = recProfile(RP_ASCENT, n);
  if (fr && (a.flags & ASC_WINDOW) && (a.phase == AP_PHASE_WAIT || !(a.flags & ASC_ARMED))) { windowView(a); return; }   // 0.16.0
  float tgt = fr ? a.targetAp : NAN, atmo = progAtmosphere(k.soi);
  float xmax = 20000, ymax = !isnan(tgt) ? tgt * 1.15f : 20000;
  for (uint16_t i = 0; i < n; i++) { xmax = fmaxf(xmax, pt[i].x * 1.15f); ymax = fmaxf(ymax, pt[i].y * 1.1f); }
  float xs = niceStep(xmax, 3), ys = niceStep(ymax, 4);
  xmax = niceUp(xmax, xs); ymax = niceUp(ymax, ys);
  snprintf(s, sizeof s, "pl|%u|%.0f|%.0f|%.0f", n, (double)xmax, (double)ymax, (double)tgt);
  if (!part(5, s)) return;
  Plot p = { 698, 196, 900, 390, 0, xmax, 0, ymax };
  clr(652, 176, 914, 428);
  TFT.drawRect(p.x0, p.y0, p.x1 - p.x0 + 1, p.y1 - p.y0 + 1, C_FRAME);
  plotScales(p, xs, ys, 1000, 1000, "DOWNRANGE km", "ALT km");
  if (atmo > 0 && atmo < ymax) { dashH(p.x0 + 1, p.x1, PY(p, atmo), C_AIR); TR(F12(), p.x1 - 3, PY(p, atmo) + 3, "atmo", C_AIR); }
  if (!isnan(tgt)) { TFT.drawFastHLine(p.x0 + 1, PY(p, tgt), p.x1 - p.x0 - 1, TFT_CYAN); T(F12(), p.x0 + 4, PY(p, tgt) - 15, "TGT Ap", TFT_CYAN); }
  int16_t px = -1, py = 0;
  for (uint16_t i = 0; i < n; i++) {
    int16_t x = PX(p, pt[i].x), y = PY(p, pt[i].y);
    if (px >= 0) { TFT.drawLine(px, py, x, y, TFT_GREEN); TFT.drawLine(px, py - 1, x, y - 1, TFT_GREEN); }
    px = x; py = y;
  }
  if (n) vessel(PX(p, pt[n - 1].x), PY(p, pt[n - 1].y));
  else TC(F16(), (p.x0 + p.x1) / 2, (p.y0 + p.y1) / 2 - 8, "NOT FLOWN", C_DIM_GREY());
}

// An orbit picture: the body, its air, the orbit in green, an optional second orbit
// dashed, the vessel at its true anomaly, Ap and Pe. Returns the scale (0 none).
struct OrbitView { int16_t cx, cy; double sc; double R; };
static OrbitView orbitView(int16_t x0, int16_t y0, int16_t x1, int16_t y1, double R, double atmo, float ap, float pe, float ap2, float pe2) {
  OrbitView v = { (int16_t)((x0 + x1) / 2), (int16_t)((y0 + y1) / 2), 0, R };
  double ra = R + fmax(ap, isnan(ap2) ? ap : ap2), rp = R + pe;
  if (ap < 0) ra = 3 * rp;                           // hyperbolic: show its near part
  ra = fmax(ra, R + atmo);
  double wx = (x1 - x0) / 2.0 - 6, wy = (y1 - y0) / 2.0 - 6;
  v.sc = fmin(wx * 2 / (ra + fmax(rp, R + atmo)), wy / ra);
  v.cx = (int16_t)((x0 + x1) / 2 + (ra - fmax(rp, R + atmo)) / 2 * v.sc);
  return v;
}
static void orbitBody(const OrbitView &v, double atmo) {
  int16_t r = (int16_t)fmax(3, v.R * v.sc);
  TFT.fillCircle(v.cx, v.cy, r, C_BODY);
  TFT.drawCircle(v.cx, v.cy, r, TFT_SKY);
  if (atmo > 0) TFT.drawCircle(v.cx, v.cy, (int16_t)((v.R + atmo) * v.sc), C_AIR);
}
static void apsisMarks(const OrbitView &v, float ap, float pe) {
  float x, y;
  orbitPoint(v.cx, v.cy, v.R, ap, pe, v.sc, 0, x, y);
  TFT.fillCircle((int16_t)x, (int16_t)y, 4, TFT_WHITE); T(F12(), (int16_t)x - 22, (int16_t)y - 18, "Pe", TFT_WHITE);
  if (ap > 0) { orbitPoint(v.cx, v.cy, v.R, ap, pe, v.sc, M_PI, x, y); TFT.fillCircle((int16_t)x, (int16_t)y, 4, TFT_WHITE); T(F12(), (int16_t)x + 6, (int16_t)y - 18, "Ap", TFT_WHITE); }
}

// P20 ORBIT DATA: the orbit with Ap, Pe and the vessel, the air, the MARK dashed grey
static void pageOrbitData() {
  const KspData &k = ksp();
  bool ok = live() && k.apsValid;
  if (part(0, "frame")) frame("ORBIT");
  if (!g_liveTick && !g_force) return;
  double mu, R, atmo;
  bool body = progBodyMu(k.soi, mu, R, atmo);
  float map = NAN, mpe = NAN; bool marked = progMarkApPe(map, mpe);
  char s[112]; snprintf(s, sizeof s, "o|%d|%.0f|%.0f|%.2f|%d|%.0f|%.0f", ok && body, (double)(k.apoapsis / 200), (double)(k.periapsis / 200), (double)(k.orbValid ? k.trueAnomaly : 0), marked, (double)map, (double)mpe);
  if (!part(1, s)) return;
  clr(652, 178, PANEL_X1 - 1, 542);
  if (!(ok && body)) { TC(F16(), 832, 340, ok ? "UNKNOWN BODY" : "NO ORBIT DATA", C_DIM_GREY()); return; }
  OrbitView v = orbitView(656, 196, 1008, 512, R, atmo, k.apoapsis, k.periapsis, marked ? map : NAN, mpe);
  orbitBody(v, atmo);
  if (marked) orbitPath(v.cx, v.cy, R, map, mpe, v.sc, TFT_GREY, true, 190);
  orbitPath(v.cx, v.cy, R, k.apoapsis, k.periapsis, v.sc, TFT_GREEN, false, 190);
  apsisMarks(v, k.apoapsis, k.periapsis);
  if (k.orbValid) { float x, y; orbitPoint(v.cx, v.cy, R, k.apoapsis, k.periapsis, v.sc, k.trueAnomaly, x, y); vessel((int16_t)x, (int16_t)y); }
  T(F12(), 658, 182, k.soi, TFT_SKY);
  if (marked) T(F12(), 658, 526, "grey dashed: MARK", TFT_GREY);
  if (atmo > 0) { char b[32]; snprintf(b, sizeof b, "atmosphere %.0f km", atmo / 1000); TR(F12(), 1008, 526, b, C_AIR); }
}

// P30 ORBITAL: the orbit, the planned one dashed cyan, the burn's point, time to burn and dV left
static void pageOrbital() {
  const KspData &k = ksp(); const OrbitalFrame &o = apFrames().orbital;
  bool ok = live() && k.apsValid, fr = o.valid && fresh(3);
  if (part(0, "frame")) frame("ORBIT");
  char s[112];
  bool armed = fr && (o.flags & ORB_ARMED);
  float t = armed && o.phase >= BP_PHASE_PLANNED && o.phase < BP_PHASE_DONE ? o.tIgnition : NAN;
  snprintf(s, sizeof s, "t|%.0f|%.0f|%.0f", (double)t, (double)(armed ? o.dvRemaining : -1), (double)(armed ? o.dvTotal : -1));
  if (part(2, s)) {
    clr(652, 462, PANEL_X1 - 1, 542);
    T(F12(), 660, 466, "TIME TO BURN", C_LBL);
    char b[16]; if (isnan(t)) snprintf(b, sizeof b, "---"); else fmtClock(t, b, sizeof b);
    TR(F16(), 1006, 464, b, isnan(t) ? C_DIM_GREY() : TFT_GREEN);
    bar(660, 482, 346, 16, isnan(t) ? 0 : 1 - fminf(fmaxf(t, 0), 600) / 600, TFT_DARK_GREEN);
    T(F12(), 660, 508, "dV LEFT", C_LBL);
    char d[24] = "---";
    if (armed && o.dvTotal > 0) { fmtNum(o.dvRemaining, 1, d, sizeof d); strcat(d, " m/s"); }
    bar(740, 504, 266, 18, armed && o.dvTotal > 0 ? o.dvRemaining / o.dvTotal : 0, TFT_ORANGE, d);
  }
  if (!g_liveTick && !g_force) return;
  double mu, R, atmo;
  bool body = progBodyMu(k.soi, mu, R, atmo);
  float pap = NAN, ppe = NAN; int8_t burnAt = -1;       // the plan; the burn at Pe (0) or Ap (1)
  if (armed && o.mode == BP_MODE_AP) { pap = o.targetAp; ppe = k.periapsis; burnAt = 0; }
  if (armed && o.mode == BP_MODE_PE) { pap = k.apoapsis; ppe = o.targetPe; burnAt = 1; }
  if (armed && o.mode == BP_MODE_CIRC && k.apoapsis > 0) {        // 0.10.0: the circle at the burn apsis
    bool atAp = o.sub != 2; pap = ppe = atAp ? k.apoapsis : k.periapsis; burnAt = atAp ? 1 : 0;
  }
  snprintf(s, sizeof s, "o|%d|%.0f|%.0f|%.0f|%.0f|%d|%.2f", ok && body, (double)(k.apoapsis / 200), (double)(k.periapsis / 200), (double)pap, (double)ppe, burnAt, (double)(k.orbValid ? k.trueAnomaly : 0));
  if (!part(1, s)) return;
  clr(652, 178, PANEL_X1 - 1, 460);
  if (!(ok && body)) { TC(F16(), 832, 320, ok ? "UNKNOWN BODY" : "NO ORBIT DATA", C_DIM_GREY()); return; }
  OrbitView v = orbitView(656, 196, 1008, 456, R, atmo, k.apoapsis, k.periapsis, pap, ppe);
  orbitBody(v, atmo);
  if (!isnan(pap)) orbitPath(v.cx, v.cy, R, pap, ppe, v.sc, TFT_CYAN, true, 150);
  orbitPath(v.cx, v.cy, R, k.apoapsis, k.periapsis, v.sc, TFT_GREEN, false, 150);
  if (k.orbValid) { float x, y; orbitPoint(v.cx, v.cy, R, k.apoapsis, k.periapsis, v.sc, k.trueAnomaly, x, y); vessel((int16_t)x, (int16_t)y); }
  if (burnAt >= 0) {
    float x, y; orbitPoint(v.cx, v.cy, R, k.apoapsis, k.periapsis, v.sc, burnAt ? M_PI : 0, x, y);
    TFT.fillCircle((int16_t)x, (int16_t)y, 7, TFT_ORANGE);
    T(F12(), (int16_t)x + (burnAt ? 10 : -48), (int16_t)y - 20, "BURN", TFT_ORANGE);
  }
  T(F12(), 658, 182, k.soi, TFT_SKY);
  if (!isnan(pap)) TR(F12(), 1008, 182, "cyan dashed: planned", TFT_CYAN);
}

// P21 MANEUVER: the countdown to the burn's start, node / stage / vessel dV on one scale,
// and where the node points, on a ball seen from the vessel
static void pageManeuver() {
  const KspData &k = ksp();
  bool L = live();
  if (part(0, "frame")) frame("BURN");
  char s[112];
  bool nd = L && k.nodeValid;
  float t = nd ? k.nodeTime - k.nodeDuration / 2 : NAN;
  snprintf(s, sizeof s, "t|%.0f", (double)t);
  if (part(1, s)) {
    clr(652, 180, PANEL_X1 - 1, 236);
    T(F12(), 662, 186, "TIME TO START", C_LBL);
    char b[16]; if (nd) fmtClock(t, b, sizeof b); else snprintf(b, sizeof b, "NO NODE");
    TR(F16(), 1004, 184, b, nd ? (t < 0 ? TFT_ORANGE : TFT_GREEN) : C_DIM_GREY());
    bar(662, 206, 342, 22, nd ? 1 - fminf(fmaxf(t, 0), 1200) / 1200 : 0, TFT_DARK_GREEN);
  }
  bool dv = L && k.dvValid;
  snprintf(s, sizeof s, "dv|%d|%.0f|%.0f|%.0f", nd, (double)(nd ? k.nodeDv : 0), (double)(dv ? k.stageDv : -1), (double)(dv ? k.totalDv : -1));
  if (part(2, s)) {
    clr(652, 244, PANEL_X1 - 1, 358);
    float full = fmaxf(fmaxf(nd ? k.nodeDv : 0, dv ? k.totalDv : 0), 1);
    struct { const char *n; float v; uint16_t c; bool ok; } r[3] = { { "NODE dV", nd ? k.nodeDv : 0, TFT_CYAN, nd }, { "STAGE", dv ? k.stageDv : 0, TFT_ORANGE, dv }, { "VESSEL", dv ? k.totalDv : 0, TFT_GREEN, dv } };
    for (int i = 0; i < 3; i++) {
      int16_t y = 250 + i * 28;
      T(F12(), 662, y + 4, r[i].n, C_LBL);
      char b[16]; if (r[i].ok) fmtNum(r[i].v, 0, b, sizeof b); else snprintf(b, sizeof b, "---");
      bar(742, y, 262, 20, r[i].ok ? r[i].v / full : 0, r[i].c, b);
    }
    if (dv && nd) {
      int16_t x = 744 + (int16_t)(258 * k.stageDv / full);
      dashV(x, 246, 334, TFT_ORANGE);
      const char *m = k.totalDv < k.nodeDv ? "NOT ENOUGH dV" : k.stageDv < k.nodeDv ? "STAGING DURING THE BURN" : "THIS STAGE IS ENOUGH";
      T(F12(), 662, 340, m, k.totalDv < k.nodeDv ? TFT_RED : k.stageDv < k.nodeDv ? TFT_ORANGE : TFT_GREEN);
    }
  }
  bool rot = L && k.rotValid;
  float dh = nd && rot ? wrap180(k.nodeHeading - k.heading) : NAN, dp = nd && rot ? k.nodePitch - k.pitch : NAN;
  snprintf(s, sizeof s, "ball|%d|%.0f|%.0f|%.0f|%.0f", nd && rot, (double)(rot ? k.pitch : 0), (double)(rot ? k.roll / 5 : 0), (double)dh, (double)dp);
  if (part(3, s)) {
    const int16_t bx = 832, by = 458, br = 66;
    clr(652, 362, PANEL_X1 - 1, 542);
    char b[48];
    if (nd) snprintf(b, sizeof b, "NODE  HDG %03d  PITCH %+.0f", (int)lrintf(wrap360(k.nodeHeading)) % 360, (double)k.nodePitch); else snprintf(b, sizeof b, "NO NODE");
    TC(F12(), bx, by - br - 20, b, nd ? TFT_CYAN : C_DIM_GREY());
    // the ball: sky above the horizon at the vessel's pitch, ground below, 2 px a degree
    const float ppd = 2.0f;
    float hy = rot ? by + k.pitch * ppd : by;
    for (int16_t dy = -br; dy <= br; dy++) {
      int16_t hw = (int16_t)sqrtf((float)(br * br - dy * dy));
      int16_t y = by + dy;
      TFT.drawFastHLine(bx - hw, y, 2 * hw + 1, y < hy ? (uint16_t)0x0109 : (uint16_t)0x2102);
    }
    TFT.drawCircle(bx, by, br, C_FRAME);
    if (hy > by - br && hy < by + br) { int16_t hw = (int16_t)sqrtf(fmaxf(0, (float)(br * br) - (hy - by) * (hy - by))); TFT.drawFastHLine(bx - hw, (int16_t)hy, 2 * hw, TFT_WHITE); }
    for (int p = -30; p <= 30; p += 10) {
      if (!p) continue;
      float y = hy - p * ppd;
      if (y > by - br + 6 && y < by + br - 6) TFT.drawFastHLine(bx - 16, (int16_t)y, 32, C_LBL);
    }
    TFT.drawFastHLine(bx - 30, by, 20, TFT_YELLOW); TFT.drawFastHLine(bx + 10, by, 20, TFT_YELLOW);
    TFT.drawFastHLine(bx - 30, by + 1, 20, TFT_YELLOW); TFT.drawFastHLine(bx + 10, by + 1, 20, TFT_YELLOW);
    if (nd && rot) {
      float mx = bx + dh * ppd, my = by - dp * ppd, ddx = mx - bx, ddy = my - by, dd = sqrtf(ddx * ddx + ddy * ddy);
      bool off = dd > br - 12;
      if (off) { mx = bx + ddx / dd * (br - 12); my = by + ddy / dd * (br - 12); }
      TFT.drawCircle((int16_t)mx, (int16_t)my, 9, TFT_CYAN); TFT.drawCircle((int16_t)mx, (int16_t)my, 10, TFT_CYAN);
      TFT.drawFastHLine((int16_t)mx - 16, (int16_t)my, 32, TFT_CYAN); TFT.drawFastVLine((int16_t)mx, (int16_t)my - 16, 32, TFT_CYAN);
      if (off) T(F12(), bx + br + 10, by - 6, "OFF BALL", TFT_CYAN);
    }
  }
}

// P22 ENTRY: altitude against speed. ENTRY: the corridor (judging Pe, the white diamond)
// and the flown path in yellow; inside the air the corridor dims. TERMINAL, below 1000
// m/s and 25 km: the chute bands by dynamic pressure, at the present density
uint8_t panelEntryScale() { return g_entryScale; }
static void pageEntry() {
  const KspData &k = ksp();
  bool L = live();
  BodyParams bp = getBodyParams(k.soi);
  bool atm = bp.hasAtmo && bp.lowSpace > 0;
  bool term = L && atm && k.velValid && k.altValid && k.surfaceVel < 1000 && k.altitude < 25000;
  uint8_t chute = panelChuteState();
  char s[112];
  if (part(0, term ? "frame|T" : "frame|E")) frame(term ? "ENTRY - TERMINAL" : "ENTRY");
  g_entryScale = term ? 1 : 0;
  if (!g_liveTick && !g_force) return;
  float tgt = progTgtPe();
  snprintf(s, sizeof s, "pl|%d|%d|%u|%.0f|%.0f|%.0f|%.0f|%u|%.0f", L, term, g_trN, (double)(L ? k.surfaceVel / 5 : 0), (double)(L ? k.altitude / 100 : 0),
           (double)(L && k.apsValid ? k.periapsis / 200 : 0), (double)tgt, chute, (double)(k.atmoValid ? k.airDensity * 1000 : 0));
  if (!part(1, s)) return;
  clr(652, 178, PANEL_X1 - 1, 542);
  if (!L) { TC(F16(), 832, 340, "NO FLIGHT DATA", C_DIM_GREY()); return; }
  if (!atm) { TC(F16(), 832, 330, "NO ATMOSPHERE", C_DIM_GREY()); TC(F12(), 832, 356, k.soi, C_LBL); return; }
  const float top = bp.lowSpace;
  const float vc = bp.escapeVelocity > 1 ? bp.escapeVelocity / 1.41421356f : 1;
  Plot p;
  float xs, ys;
  if (term) { p = { 700, 198, 1004, 478, 0, 1000, 0, 25000 }; xs = 200; ys = 5000; }
  else {
    float vmax = niceUp(vc * 1.8f, 1000), hmax = niceUp(top * 1.15f, 10000);
    for (uint16_t i = 0; i < g_trN; i++) vmax = fmaxf(vmax, niceUp(g_tr[i].spd, 1000));
    p = { 700, 198, 1004, 478, 0, vmax, 0, hmax }; xs = niceStep(vmax, 4); ys = niceStep(hmax, 4);
  }
  const bool inside = k.altitude < top;
  if (!term) {
    // the corridor's bands, each speed column by the shared rule
    for (int16_t x = p.x0 + 1; x < p.x1; x++) {
      float v = p.xlo + (x - p.x0) * (p.xhi - p.xlo) / (p.x1 - p.x0);
      ReCorridor c = kdcReCorridor(bp, v);
      int16_t yd = PY(p, c.dangerLine), ys2 = PY(p, c.safeTop), yt = PY(p, top);
      if (!inside) {
        TFT.drawFastVLine(x, yd, p.y1 - yd, C_ZONE_RED);
        TFT.drawFastVLine(x, ys2, yd - ys2, C_ZONE_GRN);
        TFT.drawFastVLine(x, yt, ys2 - yt, C_ZONE_CYN);
        TFT.drawFastVLine(x, p.y0 + 1, yt - p.y0 - 1, C_ZONE_GRY);
        TFT.drawPixel(x, yd, TFT_RED); TFT.drawPixel(x, yd + 1, TFT_RED);
        TFT.drawPixel(x, ys2, TFT_GREEN); TFT.drawPixel(x, ys2 + 1, TFT_GREEN);
      } else if (x % 3 == 0) {
        TFT.drawPixel(x, yd, 0x7800); TFT.drawPixel(x, ys2, TFT_DARK_GREEN);
      }
    }
    TFT.drawFastHLine(p.x0 + 1, PY(p, top), p.x1 - p.x0 - 1, TFT_SKY);
    if (!inside) {
      ReCorridor c = kdcReCorridor(bp, 0);              // the labels at the left, where the lines are flat
      int16_t lx = p.x0 + 6;
      T(F12(), lx, PY(p, (top + p.yhi) / 2) - 6, "NO RE-ENTRY", C_LBL, C_ZONE_GRY);
      T(F12(), lx, PY(p, (top + c.safeTop) / 2) - 6, "AEROBRAKE", TFT_CYAN, C_ZONE_CYN);
      T(F12(), lx, PY(p, c.safeTop) + 6, "SAFE", TFT_GREEN, C_ZONE_GRN);
      T(F12(), lx, PY(p, c.dangerLine / 2) - 6, "DANGER", TFT_RED, C_ZONE_RED);
      dashH(p.x0 + 1, p.x1, PY(p, tgt), TFT_CYAN);
      int16_t ty = PY(p, tgt); tri(p.x1 + 1, ty, p.x1 + 11, ty - 7, p.x1 + 11, ty + 7, TFT_CYAN);
    }
    TFT.drawFastVLine(PX(p, vc), p.y0 + 1, 14, C_FRAME); T(F12(), PX(p, vc) + 3, p.y0 + 3, "ORBITAL", C_FRAME, inside ? C_BG : C_ZONE_GRY);
  } else {
    // the chute bands at the present density (the Annunciator's CHUTE ENV rule)
    float vm = kdcChuteSafeSpeed(KCM_CHUTE_MAIN_MAX_Q, k.atmoValid ? k.airDensity : 0);
    float vd = kdcChuteSafeSpeed(KCM_CHUTE_DROGUE_MAX_Q, k.atmoValid ? k.airDensity : 0);
    int16_t xm = PX(p, vm), xd = PX(p, vd);
    TFT.fillRect(p.x0 + 1, p.y0 + 1, xm - p.x0 - 1, p.y1 - p.y0 - 1, C_ZONE_GRN);
    if (xd > xm) TFT.fillRect(xm, p.y0 + 1, xd - xm, p.y1 - p.y0 - 1, C_ZONE_AMB);
    if (p.x1 > xd) TFT.fillRect(xd, p.y0 + 1, p.x1 - xd, p.y1 - p.y0 - 1, C_ZONE_RED);
    if (xm < p.x1) TFT.drawFastVLine(xm, p.y0 + 1, p.y1 - p.y0 - 1, TFT_GREEN);
    if (xd < p.x1) TFT.drawFastVLine(xd, p.y0 + 1, p.y1 - p.y0 - 1, TFT_ORANGE);
    if (xm - p.x0 > 50) { TC(F12(), (p.x0 + xm) / 2, p.y0 + 6, "MAIN", TFT_GREEN, C_ZONE_GRN); TC(F12(), (p.x0 + xm) / 2, p.y0 + 22, "SAFE", TFT_GREEN, C_ZONE_GRN); }
    if (xd - xm > 50) { TC(F12(), (xm + xd) / 2, p.y0 + 6, "DROGUE", TFT_ORANGE, C_ZONE_AMB); TC(F12(), (xm + xd) / 2, p.y0 + 22, "ONLY", TFT_ORANGE, C_ZONE_AMB); }
    if (p.x1 - xd > 70) TC(F12(), (xd + p.x1) / 2, p.y1 - 18, "NO CHUTES", TFT_RED, C_ZONE_RED);
    // where the limits were, at the densities flown through: the envelope over altitude
    for (int pass = 0; pass < 2; pass++) {
      float q = pass ? KCM_CHUTE_DROGUE_MAX_Q : KCM_CHUTE_MAIN_MAX_Q;
      for (uint16_t i = 0; i < g_trN; i++) {
        if (!(g_tr[i].rho > 1e-6f) || g_tr[i].alt > p.yhi) continue;
        float v = kdcChuteSafeSpeed(q, g_tr[i].rho);
        if (v < p.xhi) TFT.fillRect(PX(p, v) - 1, PY(p, g_tr[i].alt) - 1, 3, 3, pass ? TFT_ORANGE : TFT_GREEN);
      }
    }
  }
  TFT.drawRect(p.x0, p.y0, p.x1 - p.x0 + 1, p.y1 - p.y0 + 1, C_FRAME);
  plotScales(p, xs, ys, 1, 1000, "SURFACE SPEED m/s", "ALT km");
  // the flown path
  int16_t px = -1, py = 0;
  for (uint16_t i = 0; i < g_trN; i++) {
    if (g_tr[i].alt > p.yhi * 1.02f || g_tr[i].spd > p.xhi * 1.02f) { px = -1; continue; }
    int16_t x = PX(p, g_tr[i].spd), y = PY(p, g_tr[i].alt);
    if (px >= 0) { TFT.drawLine(px, py, x, y, TFT_YELLOW); TFT.drawLine(px + 1, py, x + 1, y, TFT_YELLOW); }
    px = x; py = y;
  }
  int16_t vx = PX(p, k.surfaceVel), vy = PY(p, k.altitude);
  if (!term && !inside && k.apsValid) {                 // the Pe the corridor judges
    int16_t ey = PY(p, fmaxf(k.periapsis, 0));
    dashV(vx, vy + 10, ey - 8, TFT_WHITE);
    diamond(vx, ey, 8, TFT_WHITE);
    char b[16]; snprintf(b, sizeof b, "Pe %.0f", (double)(k.periapsis / 1000)); T(F12(), vx + 12, ey - 6, b, TFT_WHITE, C_BG);
  }
  vessel(vx, vy);
  // the key, or the chute windows
  if (!term) {
    T(F12(), 656, 516, inside ? "yellow: flown path" : "yellow: path   white: Pe", inside ? TFT_YELLOW : C_LBL);
    TR(F12(), 1008, 516, inside ? "corridor dimmed: inside" : "cyan: TGT Pe", inside ? C_LBL : TFT_CYAN);
  } else {
    uint16_t c = chute == KDC_CHUTE_GREEN ? TFT_GREEN : chute == KDC_CHUTE_YELLOW ? TFT_ORANGE : chute == KDC_CHUTE_RED ? TFT_RED : C_LBL;
    char b[24]; fmtNum(k.surfaceVel, 0, b, sizeof b); strcat(b, " m/s");
    T(F16(), 656, 522, b, c);                          // one line under the axis title
    T(F12(), 740, 526, chute == KDC_CHUTE_GREEN ? "MAIN OK" : "MAIN WAIT", chute == KDC_CHUTE_GREEN ? TFT_GREEN : TFT_ORANGE);
    T(F12(), 820, 526, chute == KDC_CHUTE_RED ? "DROGUE WAIT" : "DROGUE OK", chute == KDC_CHUTE_RED ? TFT_RED : TFT_GREEN);
    TR(F12(), 1008, 526, "q limits", C_LBL);
  }
}

// P23 SURFACE: radar and V/S tapes, time to impact, the ground track on the compass
static void pageSurface() {
  const KspData &k = ksp();
  bool L = live();
  if (part(0, "frame")) frame("SURFACE");
  char s[112];
  float h = L && k.altValid ? k.radarAlt : NAN, vv = L && k.velValid ? k.verticalVel : NAN;
  snprintf(s, sizeof s, "h|%.0f", (double)h);
  if (part(1, s)) tape(658, 232, 70, 282, "RADAR m", !isnan(h), h, { 1000, 50, 4, 1, 0 }, NAN, 0, NAN, 0, TFT_GREEN);
  snprintf(s, sizeof s, "vv|%.1f", (double)vv);
  if (part(2, s)) tape(758, 232, 62, 282, "V/S m/s", !isnan(vv), vv, { 60, 5, 2, 1, 0 }, NAN, 0, NAN, 1, TFT_GREEN);
  float hdg = L && k.rotValid ? k.heading : NAN, trk = L && k.rotValid ? k.srfVelHeading : NAN;
  snprintf(s, sizeof s, "c|%.0f|%.0f", (double)hdg, (double)trk);
  if (part(3, s)) { compass(926, 300, 70, !isnan(hdg), hdg, NAN, 0, trk, NAN); TC(F12(), 926, 382, "magenta: ground track", TFT_MAGENTA); }
  float t = (!isnan(h) && !isnan(vv) && vv < -0.1f) ? h / -vv : NAN;
  snprintf(s, sizeof s, "t|%.0f", (double)t);
  if (part(4, s)) {
    clr(846, 410, PANEL_X1 - 1, 542);
    T(F12(), 852, 414, "TIME TO IMPACT", C_LBL);
    char b[16]; if (isnan(t)) snprintf(b, sizeof b, "NOT FALLING"); else fmtClock(t, b, sizeof b);
    uint16_t c = isnan(t) ? C_DIM_GREY() : t < 10 ? TFT_RED : t < 30 ? TFT_ORANGE : TFT_GREEN;
    window(852, 448, 150, nullptr, b, c);
    bar(852, 486, 150, 18, isnan(t) ? 0 : 1 - fminf(t, 60) / 60, c);
    T(F12(), 852, 512, "at the present rate", C_LBL);
  }
}

// P24 DELTA-V: the vessel's dV split into this stage and the later ones; what each of
// CIRC, the node and escape takes against it; the stage's burn time against the vessel's
static void pageDeltaV() {
  const KspData &k = ksp();
  bool L = live() && k.dvValid;
  if (part(0, "frame")) frame("DELTA-V BUDGET");
  if (!g_liveTick && !g_force) return;
  double mu, R, atmo; bool body = progBodyMu(k.soi, mu, R, atmo);
  float circ = NAN, esc = NAN, node = L && k.nodeValid ? k.nodeDv : NAN;
  if (L && body && k.apsValid && k.orbValid && k.sma > 0 && k.eccentricity < 1) {
    double rA = R + k.apoapsis, v2 = mu * (2.0 / rA - 1.0 / k.sma);
    circ = fabsf((float)(sqrt(mu / rA) - (v2 > 0 ? sqrt(v2) : 0)));
  }
  if (L && body && k.altValid && k.velValid) esc = (float)fmax(0, sqrt(2.0 * mu / (R + k.altitude)) - k.orbitalVel);
  char s[112]; snprintf(s, sizeof s, "d|%d|%.0f|%.0f|%.0f|%.0f|%.0f|%.0f|%.0f", L, (double)k.stageDv, (double)k.totalDv, (double)circ, (double)node, (double)esc, (double)k.stageBurn, (double)k.totalBurn);
  if (!part(1, s)) return;
  clr(652, 178, PANEL_X1 - 1, 542);
  if (!L) { TC(F16(), 832, 340, "NO DELTA-V DATA", C_DIM_GREY()); return; }
  const int16_t x0 = 662, x1 = 1004;
  float full = fmaxf(k.totalDv, 1);
  char b[48], n[16];
  fmtNum(k.totalDv, 0, n, sizeof n); snprintf(b, sizeof b, "VESSEL %s m/s", n); T(F12(), x0, 188, b, C_LBL);
  int16_t xs = x0 + (int16_t)((x1 - x0) * fminf(k.stageDv / full, 1));
  TFT.fillRect(x0, 206, xs - x0, 40, TFT_ORANGE);
  TFT.fillRect(xs, 206, x1 - xs, 40, TFT_DARK_GREEN);
  TFT.drawRect(x0, 206, x1 - x0, 40, TFT_WHITE);
  if (xs - x0 > 64) TC(F12(), (x0 + xs) / 2, 220, "STAGE", TFT_BLACK, TFT_ORANGE);
  if (x1 - xs > 64) TC(F12(), (xs + x1) / 2, 220, "LATER", TFT_BLACK, TFT_DARK_GREEN);
  T(F12(), x0, 274, "WHAT EACH TAKES", C_LBL);
  struct { const char *n; float v; uint16_t c; } r[3] = { { "CIRC Ap", circ, TFT_SKY }, { "NODE", node, TFT_CYAN }, { "ESCAPE", esc, TFT_MAGENTA } };
  for (int i = 0; i < 3; i++) {
    int16_t y = 294 + i * 30;
    T(F12(), x0, y + 4, r[i].n, C_LBL);
    if (isnan(r[i].v)) snprintf(b, sizeof b, "---");
    else { fmtNum(r[i].v, 0, n, sizeof n); snprintf(b, sizeof b, "%s  (%+.0f left)", n, (double)(k.totalDv - r[i].v)); }
    bar(740, y, 264, 22, isnan(r[i].v) ? 0 : r[i].v / full, !isnan(r[i].v) && r[i].v > k.totalDv ? TFT_RED : r[i].c, b);
  }
  int16_t xl = 742 + (int16_t)(260 * fminf(k.stageDv / full, 1));
  dashV(xl, 290, 384, TFT_ORANGE);
  T(F12(), x0, 404, "BURN TIME", C_LBL);
  if (k.burnValid && k.totalBurn > 0) {
    bar(x0, 422, x1 - x0, 20, k.stageBurn / k.totalBurn, TFT_ORANGE);
    char a[16], c2[16];
    snprintf(a, sizeof a, "%02ld:%02ld", (long)k.stageBurn / 60, (long)k.stageBurn % 60);
    snprintf(c2, sizeof c2, "%02ld:%02ld", (long)k.totalBurn / 60, (long)k.totalBurn % 60);
    snprintf(b, sizeof b, "STAGE %s of %s", a, c2); T(F12(), x0, 450, b, TFT_ORANGE);
  } else bar(x0, 422, x1 - x0, 20, 0, TFT_ORANGE, "---");
  T(F12(), x0, 520, "orange dashed: this stage's dV", TFT_ORANGE);
}

// P40 TRANSFER: the two orbits, the transfer half ellipse, burn 1, the phase angle
static void pageTransfer() {
  const ProgTransferGfx &t = progTransferGfx();
  if (part(0, "frame")) frame("TRANSFER");
  if (!g_liveTick && !g_force) return;
  char s[112]; snprintf(s, sizeof s, "x|%d|%d|%.0f|%.0f|%.1f|%s", t.ok, t.planet, t.r1 / 1000, t.r2 / 1000, (double)t.phase, t.dest);
  if (!part(1, s)) return;
  clr(652, 178, PANEL_X1 - 1, 542);
  if (!t.ok) { TC(F16(), 832, 340, "NO ORBIT DATA", C_DIM_GREY()); return; }
  const int16_t cx = 832, cy = 352;
  double outer = fmax(t.r1, t.r2), inner = fmin(t.r1, t.r2), sc = 150.0 / outer;
  double kIn = inner * sc < 36 ? 36 / (inner * sc) : 1;     // the inner orbit drawn larger when it would be lost
  int16_t rIn = (int16_t)(inner * sc * kIn), rOut = (int16_t)(outer * sc);
  int16_t rBody = (int16_t)fmax(5, fmin(t.centreR * sc * kIn, rIn - 8));
  bool raise = t.r2 >= t.r1;
  TFT.fillCircle(cx, cy, rBody, t.planet ? TFT_YELLOW : C_BODY);
  if (!t.planet) TFT.drawCircle(cx, cy, rBody, TFT_SKY);
  TFT.drawCircle(cx, cy, rIn, raise ? TFT_GREEN : TFT_GREY);
  TFT.drawCircle(cx, cy, rOut, raise ? TFT_GREY : TFT_GREEN);
  // the half ellipse: from the burn (right) to the far side (left)
  double a = (rIn + rOut) / 2.0, c = (rOut - rIn) / 2.0, b = sqrt(fmax(a * a - c * c, 0));
  int16_t px = -1, py = 0;
  for (int k = 0; k <= 180; k += 3) {
    double th = k * M_PI / 180.0;
    int16_t x = (int16_t)(cx - c + a * cos(th)), y = (int16_t)(cy - b * sin(th));
    if (!raise) x = (int16_t)(cx + c + a * cos(th));
    if (px >= 0) { TFT.drawLine(px, py, x, y, TFT_CYAN); TFT.drawLine(px, py + 1, x, y + 1, TFT_CYAN); }
    px = x; py = y;
  }
  int16_t bx = cx + (raise ? rIn : rOut);
  TFT.fillCircle(bx, cy, 6, TFT_YELLOW);
  T(F12(), bx + 8, cy - 6, "BURN 1", TFT_YELLOW);
  if (!isnan(t.phase)) {
    float ph = t.phase * (float)M_PI / 180.0f;
    int16_t mx = cx + (int16_t)(rOut * cosf(ph)), my = cy - (int16_t)(rOut * sinf(ph));
    for (int k = 0; k <= (int)t.phase; k += 2) {
      float a1 = k * (float)M_PI / 180.0f;
      TFT.drawPixel(cx + (int16_t)(46 * cosf(a1)), cy - (int16_t)(46 * sinf(a1)), TFT_MAGENTA);
      TFT.drawPixel(cx + (int16_t)(47 * cosf(a1)), cy - (int16_t)(47 * sinf(a1)), TFT_MAGENTA);
    }
    TFT.fillCircle(mx, my, 8, TFT_LIGHT_GREY);
    char b2[40]; snprintf(b2, sizeof b2, "%s at %.1f\xB0", t.dest, (double)t.phase);
    int16_t lx = mx + 12; if (lx + W(F12(), b2) > 1008) lx = mx - 12 - W(F12(), b2);
    T(F12(), lx, my - 16 < 182 ? my + 10 : my - 16, b2, C_LBL);
    T(F12(), cx + 40, cy - 66, "PHASE", TFT_MAGENTA);
  }
  T(F12(), 658, 182, t.planet ? "Kerbol: the planets' orbits" : t.centre, TFT_SKY);
  if (kIn > 1.01) T(F12(), 658, 526, "not to scale: the inner orbit drawn larger", TFT_GREY);
}

// R against R-DOT: log range up, closing to the left, the last minute, a closure that
// arrives in two minutes; on P35 the planned stop point (cyan, at R-DOT 0)
static void rangePlot(float range, float closure, float stopAt) {
  Plot p = { 664, 200, 840, 500, -20, 20, 0, 5 };
  float rdmax = 20;
  for (uint8_t i = 0; i < g_tgN; i++) rdmax = fmaxf(rdmax, fabsf(g_tg[i].rd) * 1.2f);
  rdmax = niceUp(rdmax, 10); p.xlo = -rdmax; p.xhi = rdmax;
  TC(F12(), 752, 184, "R  vs  R-DOT", C_LBL);
  TFT.drawRect(p.x0, p.y0, p.x1 - p.x0 + 1, p.y1 - p.y0 + 1, C_FRAME);
  TFT.drawFastVLine(PX(p, 0), p.y0 + 1, p.y1 - p.y0 - 1, TFT_DARK_GREY);
  static const char *const lab[] = { "1 m", "10 m", "100 m", "1 km", "10 km", "100 km" };
  for (int d = 1; d <= 4; d++) { int16_t y = PY(p, d); TFT.drawFastHLine(p.x0, y, 6, TFT_WHITE); T(F12(), p.x0 + 8, y - 6, lab[d], C_LBL); }
  int16_t px = -1, py = 0;
  for (int i = 0; i <= 50; i++) {
    float lr = 5.0f * i / 50, rd = -fmaxf(powf(10, lr) / 120, 0.2f);
    if (rd < p.xlo) { px = -1; continue; }
    int16_t x = PX(p, rd), y = PY(p, lr);
    if (px >= 0) TFT.drawLine(px, py, x, y, TFT_ORANGE);
    px = x; py = y;
  }
  if (!isnan(stopAt) && stopAt > 0) { diamond(PX(p, 0), PY(p, log10f(fmaxf(stopAt, 1))), 9, TFT_CYAN); T(F12(), PX(p, 0) + 10, PY(p, log10f(fmaxf(stopAt, 1))) - 6, "STOP", TFT_CYAN); }
  for (uint8_t i = 0; i < g_tgN; i++) {
    bool last = i + 1 == g_tgN;
    int16_t x = PX(p, g_tg[i].rd), y = PY(p, log10f(fmaxf(g_tg[i].r, 1)));
    if (last) TFT.fillCircle(x, y, 6, TFT_GREEN); else TFT.fillRect(x - 1, y - 1, 3, 3, TFT_DARK_GREEN);
  }
  if (!g_tgN) TFT.fillCircle(PX(p, closure), PY(p, log10f(fmaxf(range, 1))), 6, TFT_GREEN);
  T(F12(), p.x0 + 4, p.y1 - 16, "orange: 2 min to arrive", TFT_ORANGE);
  TC(F12(), PX(p, -rdmax / 2), p.y1 + 6, "closing", C_LBL); TC(F12(), PX(p, rdmax / 2), p.y1 + 6, "opening", C_LBL);
}

// P41 TARGET: range (log) against range rate with the last minute, a safe closure line,
// where the target lies from the nose, and the time to arrive
static void pageTarget() {
  const KspData &k = ksp();
  bool ok = live() && k.hasTarget && k.tgtValid;
  if (part(0, "frame")) frame("RNDZ");
  if (!g_liveTick && !g_force) return;
  char s[112]; snprintf(s, sizeof s, "t|%d|%u|%.0f|%.1f|%.0f|%.0f", ok, g_tgN, (double)(ok ? log10f(fmaxf(k.tgtDistance, 1)) * 50 : 0), (double)(ok ? k.tgtClosure : 0),
                        (double)(ok && k.rotValid ? wrap180(k.tgtHeading - k.heading) : 0), (double)(ok && k.rotValid ? k.tgtPitch - k.pitch : 0));
  if (!part(1, s)) return;
  clr(652, 178, PANEL_X1 - 1, 542);
  if (!ok) { TC(F16(), 832, 340, k.hasTarget ? "NO TARGET DATA" : "NO TARGET", C_DIM_GREY()); return; }
  rangePlot(k.tgtDistance, k.tgtClosure, NAN);
  // where it lies from the nose: right and up, 90 degrees at the rim
  const int16_t cx = 928, cy = 304, r = 64;
  TC(F12(), cx, cy - r - 22, "FROM THE NOSE", C_LBL);
  TFT.drawCircle(cx, cy, r, C_FRAME); TFT.drawCircle(cx, cy, r / 2, TFT_DARK_GREY);
  TFT.drawFastHLine(cx - r, cy, 2 * r, TFT_DARK_GREY); TFT.drawFastVLine(cx, cy - r, 2 * r, TFT_DARK_GREY);
  if (k.rotValid) {
    float dx = wrap180(k.tgtHeading - k.heading), dy = k.tgtPitch - k.pitch;
    float x = dx / 90 * r, y = -dy / 90 * r, d = sqrtf(x * x + y * y);
    bool off = d > r - 6;
    if (off) { x = x / d * (r - 6); y = y / d * (r - 6); }
    diamond(cx + (int16_t)x, cy + (int16_t)y, 9, TFT_VIOLET);
    char b[32]; snprintf(b, sizeof b, "%+.0f R  %+.0f UP", (double)dx, (double)dy);
    TC(F12(), cx, cy + r + 8, b, TFT_VIOLET);
  }
  char b[16];
  if (k.tgtClosure < -0.05f) fmtClock(k.tgtDistance / -k.tgtClosure, b, sizeof b); else snprintf(b, sizeof b, "OPENING");
  window(868, 470, 120, "ARRIVE", b, k.tgtClosure < -0.05f ? TFT_GREEN : TFT_ORANGE);
}

// P42 PLANE CHANGE: the orbit from above with the line of nodes, the vessel, the arc to
// the next node; the tilt between the planes; the time to the node and the burn
static void pagePlane() {
  const KspData &k = ksp();
  const ProgPlaneGfx &g = progPlaneGfx();
  bool ok = live() && g.ok && k.orbValid;
  if (part(0, "frame")) frame("PLANE");
  if (!g_liveTick && !g_force) return;
  char s[112]; snprintf(s, sizeof s, "p|%d|%.1f|%.2f|%.2f|%.2f|%u|%.0f|%d", ok, (double)g.change, (double)g.nuNode[0], (double)g.nuNode[1], (double)(ok ? k.trueAnomaly : 0), g.next, (double)g.tNext, g.dir);
  if (!part(1, s)) return;
  clr(652, 178, PANEL_X1 - 1, 542);
  if (!ok) { TC(F16(), 832, 340, "NO PLANE DATA", C_DIM_GREY()); return; }
  // from above: a circle, the vessel at its true anomaly, the nodes at theirs
  const int16_t cx = 780, cy = 336, r = 100;
  TFT.drawCircle(cx, cy, r, TFT_GREEN); TFT.drawCircle(cx, cy, r - 1, TFT_GREEN);
  TFT.fillCircle(cx, cy, 22, C_BODY); TFT.drawCircle(cx, cy, 22, TFT_SKY);
  auto pos = [&](float nu, float rr, float &x, float &y) { x = cx + rr * cosf(nu); y = cy - rr * sinf(nu); };
  float x0, y0, x1, y1; pos(g.nuNode[0], r + 14, x0, y0); pos(g.nuNode[1], r + 14, x1, y1);
  for (int i = 0; i <= 20; i++) if (i % 2 == 0) {
    float xa = x0 + (x1 - x0) * i / 20, ya = y0 + (y1 - y0) * i / 20, xb = x0 + (x1 - x0) * (i + 1) / 20, yb = y0 + (y1 - y0) * (i + 1) / 20;
    TFT.drawLine((int16_t)xa, (int16_t)ya, (int16_t)xb, (int16_t)yb, C_LBL);
  }
  // the arc to the next node, ahead of the vessel
  float ahead = fmodf(g.nuNode[g.next] - k.trueAnomaly + 4 * (float)M_PI, 2 * (float)M_PI);
  for (int i = 0; i <= 60; i++) {
    float nu = k.trueAnomaly + ahead * i / 60, x, y; pos(nu, r + 6, x, y);
    TFT.fillRect((int16_t)x - 1, (int16_t)y - 1, 3, 3, TFT_MAGENTA);
  }
  for (int i = 0; i < 2; i++) {
    float x, y; pos(g.nuNode[i], r, x, y);
    bool nx = i == g.next;
    TFT.fillCircle((int16_t)x, (int16_t)y, nx ? 8 : 5, nx ? TFT_ORANGE : TFT_GREY);
    float lx, ly; pos(g.nuNode[i], r + 26, lx, ly);
    TC(F12(), (int16_t)lx, (int16_t)ly - 6, g.name[i] ? g.name[i] : "", nx ? TFT_ORANGE : TFT_GREY);
  }
  { float x, y; pos(k.trueAnomaly, r, x, y); vessel((int16_t)x, (int16_t)y); }
  // the tilt, drawn at no less than 5 degrees so it shows
  const int16_t tx = 940, ty = 262;
  TC(F12(), tx, 190, "TILT", C_LBL);
  float shown = fmaxf(fabsf(g.change), 5.0f) * (float)M_PI / 180.0f;
  TFT.drawFastHLine(tx - 56, ty, 112, TFT_GREY);
  TFT.drawLine(tx - (int16_t)(56 * cosf(shown)), ty + (int16_t)(56 * sinf(shown)), tx + (int16_t)(56 * cosf(shown)), ty - (int16_t)(56 * sinf(shown)), TFT_GREEN);
  char b[24]; snprintf(b, sizeof b, "%+.1f\xB0", (double)g.change); TC(F16(), tx, ty + 24, b, TFT_CYAN);
  TC(F12(), tx, ty + 46, "grey: wanted plane", TFT_GREY);
  fmtClock(g.tNext, b, sizeof b);
  window(880, 360, 120, "NEXT NODE", b, TFT_GREEN);
  T(F12(), 880, 410, "BURN", C_LBL);
  TR(F16(), 1000, 408, g.dir > 0 ? "NORMAL" : g.dir < 0 ? "ANTI-NORMAL" : "NONE", g.dir ? TFT_MAGENTA : C_DIM_GREY());
  T(F12(), 658, 526, "magenta: to the next node", TFT_MAGENTA);
}


// P35 RENDEZVOUS (0.10.0; Expansion_Autopilot_Modes.md §3.4, §5.4, §11.5). One panel,
// three views by what the executor is doing: KILL REL armed or APPR on, P41's range
// against closure with the planned stop point; TRANSFER armed, the two orbits from above
// with the transfer, the burn, the arrival and where the target will be; otherwise the
// plane: the orbit, the line of nodes, the node MATCH AT shows.
static void rdvPlane(const ProgRdv &g, uint8_t at, bool armed) {
  const KspData &k = ksp();
  const int16_t cx = 780, cy = 336, r = 100;
  TFT.drawCircle(cx, cy, r, TFT_GREEN); TFT.drawCircle(cx, cy, r - 1, TFT_GREEN);
  TFT.fillCircle(cx, cy, 22, C_BODY); TFT.drawCircle(cx, cy, 22, TFT_SKY);
  auto pos = [&](float nu, float rr, float &x, float &y) { x = cx + rr * cosf(nu); y = cy - rr * sinf(nu); };
  float x0, y0, x1, y1; pos(g.nodeNu[1], r + 14, x0, y0); pos(g.nodeNu[2], r + 14, x1, y1);
  for (int i = 0; i <= 20; i += 2) {
    float xa = x0 + (x1 - x0) * i / 20, ya = y0 + (y1 - y0) * i / 20, xb = x0 + (x1 - x0) * (i + 1) / 20, yb = y0 + (y1 - y0) * (i + 1) / 20;
    TFT.drawLine((int16_t)xa, (int16_t)ya, (int16_t)xb, (int16_t)yb, C_LBL);
  }
  float ahead = fmodf(g.nodeNu[at] - k.trueAnomaly + 4 * (float)M_PI, 2 * (float)M_PI);
  for (int i = 0; i <= 60; i++) { float x, y; pos(k.trueAnomaly + ahead * i / 60, r + 6, x, y); TFT.fillRect((int16_t)x - 1, (int16_t)y - 1, 3, 3, TFT_MAGENTA); }
  for (int i = 1; i <= 2; i++) {
    float x, y; pos(g.nodeNu[i], r, x, y);
    bool ch = i == at;
    TFT.fillCircle((int16_t)x, (int16_t)y, ch ? 8 : 5, ch ? TFT_ORANGE : TFT_GREY);
    float lx, ly; pos(g.nodeNu[i], r + 26, lx, ly);
    TC(F12(), (int16_t)lx, (int16_t)ly - 6, i == 1 ? "AN" : "DN", ch ? TFT_ORANGE : TFT_GREY);
  }
  { float x, y; pos(k.trueAnomaly, r, x, y); vessel((int16_t)x, (int16_t)y); }
  const int16_t tx = 950, ty = 250;
  TC(F12(), tx, 190, "REL INC", C_LBL);
  float shown = fmaxf(g.relInc, 5.0f) * (float)M_PI / 180.0f;
  TFT.drawFastHLine(tx - 56, ty, 112, TFT_VIOLET);
  TFT.drawLine(tx - (int16_t)(56 * cosf(shown)), ty + (int16_t)(56 * sinf(shown)), tx + (int16_t)(56 * cosf(shown)), ty - (int16_t)(56 * sinf(shown)), TFT_GREEN);
  char b[24]; snprintf(b, sizeof b, "%.2f\xB0", (double)g.relInc); TC(F16(), tx, ty + 24, b, TFT_CYAN);
  TC(F12(), tx, ty + 46, "violet: target", TFT_VIOLET);
  fmtClock(g.nodeT[at], b, sizeof b);
  window(880, 360, 120, at == 1 ? "TO THE AN" : "TO THE DN", b, armed ? TFT_GREEN : TFT_LIGHT_GREY);
  snprintf(b, sizeof b, "%.1f", (double)g.nodeDv[at]);
  window(880, 420, 120, "dV m/s", b, armed ? TFT_GREEN : TFT_LIGHT_GREY);
  T(F12(), 658, 526, at == 1 ? "orange: the AN, MATCH AT" : "orange: the DN, MATCH AT", TFT_ORANGE);
}

static void rdvTransfer(const ProgRdv &g, const OrbitalFrame &o, double mu) {
  const int16_t cx = 772, cy = 352;
  double r1 = g.r1, r2 = g.tgtSma, outer = fmax(r1, r2), sc = 112.0 / outer;
  int16_t p1 = (int16_t)(r1 * sc), p2 = (int16_t)(r2 * sc);
  TFT.fillCircle(cx, cy, 16, C_BODY); TFT.drawCircle(cx, cy, 16, TFT_SKY);
  TFT.drawCircle(cx, cy, p1, TFT_GREEN);
  TFT.drawCircle(cx, cy, p2, TFT_VIOLET);
  const double th0 = M_PI / 2, n1 = sqrt(mu / (r1 * r1 * r1)), n2 = sqrt(mu / (r2 * r2 * r2));
  const double ax = (r1 + r2) / 2, tx = M_PI * sqrt(ax * ax * ax / mu);   // the transfer time
  const bool before = o.phase < BP_PHASE_BURN;
  const double tIgn = before ? fmax(0.0, o.tIgnition) : 0;
  auto at = [&](double th, double rr, int16_t &x, int16_t &y) { x = (int16_t)(cx + rr * sc * cos(th)); y = (int16_t)(cy - rr * sc * sin(th)); };
  int16_t x, y;
  // the vessel, the target now
  at(th0, r1, x, y); vessel(x, y);
  double thT = th0 + g.phase * M_PI / 180.0;
  at(thT, r2, x, y); diamond(x, y, 9, TFT_VIOLET);
  // the burn, the half-ellipse, the arrival, the target then
  double thB = th0 + n1 * tIgn, thA = thB + M_PI;
  const double a = ax, e = fabs(r2 - r1) / (r1 + r2);
  int16_t px = -1, py = 0;
  for (int k = 0; k <= 60; k++) {
    double nu = M_PI * k / 60, rr = a * (1 - e * e) / (1 + e * cos(r2 >= r1 ? nu : nu + M_PI));
    at(thB + nu, rr, x, y);
    if (px >= 0 && k % 2 == 0) { TFT.drawLine(px, py, x, y, TFT_YELLOW); }
    px = x; py = y;
  }
  at(thB, r1, x, y); TFT.fillCircle(x, y, 6, TFT_ORANGE); T(F12(), x + 8, y - 6, "BURN", TFT_ORANGE);
  at(thA, r2, x, y); TFT.fillCircle(x, y, 5, TFT_YELLOW); T(F12(), x + 8, y - 6, "ARRIVE", TFT_YELLOW);
  at(thT + n2 * (tIgn + tx), r2, x, y); TFT.drawCircle(x, y, 7, TFT_VIOLET);
  // the phase now against the one wanted
  double want = fmod((M_PI - n2 * tx) * 180.0 / M_PI + 720.0, 360.0);
  char b[24];
  snprintf(b, sizeof b, "%.1f\xB0", (double)g.phase); window(902, 200, 100, "PHASE NOW", b, TFT_LIGHT_GREY);
  snprintf(b, sizeof b, "%.1f\xB0", want); window(902, 260, 100, "WANTED", b, TFT_MAGENTA);
  if (before) fmtClock(o.tIgnition, b, sizeof b); else snprintf(b, sizeof b, "%s", dskyPhaseName(o.phase));
  window(902, 320, 100, "BURN", b, TFT_GREEN);
  char d[16]; if (o.caDist >= 10000) snprintf(d, sizeof d, "%.1f km", (double)(o.caDist / 1000)); else snprintf(d, sizeof d, "%.0f m", (double)o.caDist);
  window(902, 380, 100, before ? "CA PLANNED" : "CA", d, TFT_CYAN);
  T(F12(), 658, 526, "yellow: the transfer   violet: the target", TFT_YELLOW);
}

static void pageRendezvous() {
  const KspData &k = ksp(); const OrbitalFrame &o = apFrames().orbital; const ProgRdv &g = progRdv();
  bool fr = o.valid && fresh(3);
  bool armed = fr && (o.flags & ORB_ARMED);
  bool kill = armed && o.mode == BP_MODE_KILL, appr = fr && (o.flags & ORB_APPR), xfer = armed && o.mode == BP_MODE_TRANSFER;
  bool tgt = live() && k.hasTarget && k.tgtValid;
  double mu = 0, R = 0, atmo = 0; bool body = progBodyMu(k.soi, mu, R, atmo);
  uint8_t view = (kill || appr) ? 1 : xfer ? 2 : 0;
  if (part(0, view == 1 ? "frame|R" : view == 2 ? "frame|X" : "frame|P")) frame(view == 1 ? "RNDZ" : view == 2 ? "TRANSFER" : "PLANE");
  if (!g_liveTick && !g_force) return;
  uint8_t at = dskyMatchAt();
  char s[112];
  if (view == 1) snprintf(s, sizeof s, "r|%d|%u|%.0f|%.1f|%.0f|%.0f|%u", tgt, g_tgN, (double)(tgt ? log10f(fmaxf(k.tgtDistance, 1)) * 50 : 0), (double)(tgt ? k.tgtClosure : 0),
                          (double)(kill ? o.tIgnition : -1), (double)(kill ? o.caDist : o.apprDist), o.phase);
  else if (view == 2) snprintf(s, sizeof s, "x|%d|%.0f|%.0f|%.1f|%.0f|%u|%.0f", g.planeOk && body, (double)(g.r1 / 1000), (double)(g.tgtSma / 1000), (double)g.phase, (double)o.tIgnition, o.phase, (double)o.caDist);
  else snprintf(s, sizeof s, "p|%d|%.2f|%.2f|%.2f|%.2f|%u|%.0f|%d", g.planeOk && k.orbValid, (double)g.relInc, (double)g.nodeNu[1], (double)g.nodeNu[2], (double)(k.orbValid ? k.trueAnomaly : 0), at, (double)g.nodeT[at], armed);
  if (!part(1, s)) return;
  clr(652, 178, PANEL_X1 - 1, 542);
  if (view == 1) {
    if (!tgt) { TC(F16(), 832, 340, k.hasTarget ? "NO TARGET DATA" : "NO TARGET", C_DIM_GREY()); return; }
    float stop = kill ? fmaxf(o.caDist, o.apprDist) : o.apprDist;
    rangePlot(k.tgtDistance, k.tgtClosure, stop);
    char b[24];
    if (kill && o.phase < BP_PHASE_BURN) { fmtClock(o.tIgnition, b, sizeof b); window(868, 210, 130, "IGNITION", b, TFT_GREEN); }
    else { snprintf(b, sizeof b, "%s", kill ? dskyPhaseName(o.phase) : "APPR"); window(868, 210, 130, kill ? "KILL REL" : "MODE", b, TFT_GREEN); }
    if (kill) { snprintf(b, sizeof b, o.caDist >= 10000 ? "%.1f km" : "%.0f m", (double)(o.caDist >= 10000 ? o.caDist / 1000 : o.caDist)); window(868, 280, 130, "CLOSEST", b, TFT_CYAN); }
    snprintf(b, sizeof b, "%.0f m", (double)o.apprDist); window(868, 350, 130, "HOLD AT", b, TFT_CYAN);
    snprintf(b, sizeof b, "%.1f m/s", (double)k.tgtSpeed); window(868, 420, 130, "REL SPEED", b, k.tgtSpeed < 0.2f ? TFT_GREEN : TFT_LIGHT_GREY);
    return;
  }
  if (view == 2) {
    if (!(g.planeOk && body && g.r1 > 0 && g.tgtSma > 0)) { TC(F16(), 832, 340, "NO TARGET ORBIT", C_DIM_GREY()); return; }
    rdvTransfer(g, o, mu);
    return;
  }
  if (!live() || !k.orbValid) { TC(F16(), 832, 340, "NO ORBIT DATA", C_DIM_GREY()); return; }
  if (!k.hasTarget) { TC(F16(), 832, 340, "NO TARGET", C_DIM_GREY()); return; }
  if (!g.planeOk) { TC(F16(), 832, 340, "NO TARGET PLANE", C_DIM_GREY()); return; }
  rdvPlane(g, at, armed && o.mode == BP_MODE_MATCH);
}

// OPS 31 POINTING (0.13.0, E-48): the sky seen from above, the zenith at the centre and
// the horizon at the rim, north up: the nose (yellow) and the target (cyan) placed by
// heading and pitch, the error and the roll in windows, the DAP set in use
static void pagePointing() {
  const KspData &k = ksp(); const OptionsFrame &o = apFrames().options;
  bool fr = apfOptionsFresh(), L = live() && k.rotValid, on = fr && (o.flags & OPT_POINT);
  bool rf = fr && (o.flags & OPT_ROLL_FREE);
  const int16_t cx = 832, cy = 352, R = 125, RC = R + 12;           // RC: what a redraw clears, the nose's triangle included
  if (part(0, "frame")) {
    frame("POINTING");
    TC(F16(), cx, cy - RC - 18, "N", TFT_YELLOW); TC(F12(), cx, cy + RC + 2, "S", C_LBL);
    T(F12(), cx + RC + 4, cy - 6, "E", C_LBL);     TR(F12(), cx - RC - 4, cy - 6, "W", C_LBL);
    T(F12(), 658, 530, "cyan: target", TFT_CYAN); TR(F12(), 1008, 530, "yellow: the nose", TFT_YELLOW);
  }
  if (!g_liveTick && !g_force) return;
  char s[112];
  snprintf(s, sizeof s, "p|%d|%d|%.0f|%.0f|%.0f|%.0f|%d", L, fr, (double)(L ? k.heading : 0), (double)(L ? k.pitch : 0),
           (double)o.heading, (double)o.pitch, on);
  auto at = [&](float hdg, float pitch, float &x, float &y) {         // the zenith at the centre, the nadir at the rim
    float r = (90.0f - pitch) / 180.0f * R, a = (hdg - 90.0f) * (float)M_PI / 180.0f;
    x = cx + r * cosf(a); y = cy + r * sinf(a);
  };
  if (part(1, s)) {
    TFT.fillCircle(cx, cy, RC, C_BG);
    TFT.drawCircle(cx, cy, R, C_FRAME);
    TFT.drawCircle(cx, cy, R / 2, C_DIM_GREY());                     // the horizon: pitch 0
    dashH(cx - R, cx + R, cy, C_DIM_GREY()); dashV(cx, cy - R, cy + R, C_DIM_GREY());
    T(F12(), cx + 4, cy - R / 2 - 14, "0\xB0", C_LBL);
    float tx = 0, ty = 0, nx = 0, ny = 0;
    if (fr) { at(o.heading, o.pitch, tx, ty); diamond((int16_t)tx, (int16_t)ty, 9, on ? TFT_CYAN : TFT_GREY); }
    if (L) {
      at(k.heading, k.pitch, nx, ny);
      if (fr) for (int i = 1; i < 10; i += 2) {                     // dashes from the nose to the target
        float a = i / 10.0f, b = (i + 1) / 10.0f;
        TFT.drawLine((int16_t)(nx + (tx - nx) * a), (int16_t)(ny + (ty - ny) * a), (int16_t)(nx + (tx - nx) * b), (int16_t)(ny + (ty - ny) * b), C_LBL);
      }
      vessel((int16_t)nx, (int16_t)ny);
    } else TC(F16(), cx, cy + 30, "NO ATTITUDE", C_DIM_GREY());
  }
  char b[24];
  if (on) snprintf(b, sizeof b, "%.1f\xB0", (double)o.error); else snprintf(b, sizeof b, "---");
  snprintf(s, sizeof s, "e|%s", b);
  if (part(2, s)) window(918, 196, 90, "ERROR", b, on ? (o.error < 2 ? TFT_GREEN : TFT_ORANGE) : C_DIM_GREY());
  char r[24];
  if (rf) snprintf(r, sizeof r, "FREE"); else if (fr) snprintf(r, sizeof r, "%+.0f\xB0", (double)o.roll); else snprintf(r, sizeof r, "---");
  snprintf(s, sizeof s, "r|%s|%.0f|%d", r, (double)(L ? k.roll : 0), L);
  if (part(3, s)) {
    window(656, 196, 90, "ROLL TGT", r, rf ? C_LBL : TFT_CYAN);
    if (L) snprintf(b, sizeof b, "%+.0f\xB0", (double)k.roll); else snprintf(b, sizeof b, "---");
    window(656, 494, 90, "ROLL", b, L ? TFT_GREEN : C_DIM_GREY());
  }
  uint8_t set = fr && (o.flags & OPT_DAP_B) ? 1 : 0;
  if (fr) snprintf(b, sizeof b, "%s %.1f\xB0/s", set ? "B" : "A", (double)o.set[set][DAP_RATE]); else snprintf(b, sizeof b, "---");
  snprintf(s, sizeof s, "d|%s", b);
  if (part(4, s)) window(888, 494, 120, "DAP  RATE", b, fr ? (set ? TFT_ORANGE : TFT_GREEN) : C_DIM_GREY());
}

/*-------------------------------------------------------------------------------------
  API
-------------------------------------------------------------------------------------*/
bool panelHas(uint8_t p) {
  switch (p) { case 31: case 11: case 12: case 30: case 35: case 63: case 81: case 82: case 91: case 20: case 21: case 22: case 23: case 24: case 40: case 41: case 42: return true; }
  return false;
}
bool panelShown(const DskyView &v) { return settings().instruments && !v.menu && !v.info && panelHas(v.program); }

void panelDraw(const DskyView &v, bool full) {
  if (!panelShown(v)) { g_prog = 0xFF; return; }
  uint32_t now = millis();
  if (full || v.program != g_prog) { g_force = true; g_prog = v.program; }
  g_liveTick = now - g_liveMs >= PANEL_REFRESH_MS;
  if (!g_force && !g_liveTick) return;
  if (g_liveTick) g_liveMs = now;
  if (g_force) for (auto &s : g_sig) s[0] = 0;
  switch (v.program) {
    case 81: pageAircraft(); break;
    case 82: pageTakeoff(); break;
    case 91: pageRover(); break;
    case 63: pageLanding(); break;
    case 11: pageAscent(); break;
    case 12: pageSpaceplane(); break;
    case 30: pageOrbital(); break;
    case 35: pageRendezvous(); break;
    case 31: pagePointing(); break;
    case 20: pageOrbitData(); break;
    case 21: pageManeuver(); break;
    case 22: pageEntry(); break;
    case 23: pageSurface(); break;
    case 24: pageDeltaV(); break;
    case 40: pageTransfer(); break;
    case 41: pageTarget(); break;
    case 42: pagePlane(); break;
  }
  g_force = false;
}
