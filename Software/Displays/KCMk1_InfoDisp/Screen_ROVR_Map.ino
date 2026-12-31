/***************************************************************************************
   Screen_ROVR_Map.ino -- ROVER MAP (mission panel, Information Display 2; 1.27.0)

   A north-up map around a rover on the ground (Expansion_Module_Spec §8.4): the trail
   driven, the heading line, the target, and the point the trail began. It takes the
   place of TARGET's rendezvous scope and of VEHICLE INFO for a rover on the surface
   (mission ladder rule 1a) and sits on the TGT key's ring (TGT -> DOCK -> NAV -> MAP)
   until the expansion frees key 6 for it.

   Positions are dead reckoning. Simpit sends no latitude or longitude, so the panel
   adds up horizontal ground speed along the ground track (srfVelHeading), from
   rovrMapService() in loop() on every screen, while a rover is on or just off the
   ground (the ladder's own surface test). That is good to a few per cent over a few
   kilometres; the target needs none of it, being placed exactly from its distance and
   bearing, so it is always right RELATIVE TO THE ROVER, which is what is steered by.
   The trail resets on a vessel change, an SOI change and leaving the flight scene; a
   hop over a crest only pauses it.

   Layout (940 x 538 content area):

     Map, x 0..599           rover at the centre, north up; three range rings, the two
                             inner ones labelled; scale chosen so the target (or, with
                             none, the whole trail) fits inside the outer ring
       white arrow           the rover, pointing along its heading
       dark green line       the heading, to the outer ring
       green dots            the trail driven
       white square          where the trail began (START)
       violet diamond        the target; hollow and on the ring when beyond it
       sky dashed line       the rover autopilot's held heading (HDG mode)
       orange crosses        the marks taken with the expansion's MARK key (1.28.0, E-22),
                             numbered; the last RM_MARKS kept
     Side column, x 601..939 BRG (to the target), HOME (distance and bearing back to the
                             trail start), TRAIL (distance driven), DRIFT (ground track
                             minus heading: a skid); then the AUTOPILOT box while the
                             rover autopilot drives, else the map key

   Distance and time to the target are NOT here: Information Display 1's ROVER screen
   carries both, and this panel's partner should not repeat them (owner, 2026-12-05).

   MARKS (1.28.0, Expansion_Module_Spec E-22). MARK on the expansion's P91 page goes to the
   master, which counts it in byte 9 of the summary it sends every cycle; rovrMapMarks()
   drops one mark at the rover's dead-reckoned position for each step of that count. A
   count that jumps by more than RM_MARKS (a master restart, or this panel's own) only
   takes the new count as its base. Marks need a trail to sit on, so none is taken off the
   surface, and they are cleared with it.

   The map is repainted whole when what it shows changes by a pixel or a degree (the
   double buffer makes that flicker-free); the side values redraw on change.
****************************************************************************************/
#include "KCMk1_InfoDisp.h"

// ── Geometry ──────────────────────────────────────────────────────────────────────────
static const int16_t RM_TOP   = 62;                 // TITLE_TOP
static const int16_t RM_DIV_X = 600;                // map | side column
static const int16_t RM_CX    = 300, RM_CY = 331;   // rover
static const int16_t RM_R     = 255;                // outer ring; rings at R/3, 2R/3, R
static const int16_t RM_SX    = RM_DIV_X + 1;
static const int16_t RM_SW    = CONTENT_W - RM_DIV_X - 1;   // 339
static const int16_t RM_BLK_H = 104, RM_LBL_H = 34, RM_VAL_H = 56;
static const int16_t RM_AP_Y  = RM_TOP + 4 * RM_BLK_H + 6;  // 484
static const int16_t RM_AP_H  = SCREEN_H - RM_AP_Y - 4;     // 112

// ── Trail ─────────────────────────────────────────────────────────────────────────────
static const uint16_t RM_N      = 256;
static const float    RM_STEP_M = 3.0f;     // a point every 3 m, doubled at each halving
static float    _rmX[RM_N], _rmY[RM_N];     // m east / north of the trail start
static uint16_t _rmCount  = 0;
static float    _rmStep   = RM_STEP_M;
static float    _rmPx = 0.0f, _rmPy = 0.0f; // the rover now
static float    _rmTrail  = 0.0f;           // distance driven, m
static uint32_t _rmLastMs = 0;

// Marks from the expansion (E-22): positions on the trail's frame, numbered from 1.
static const uint8_t RM_MARKS = 16;
static float    _rmMx[RM_MARKS], _rmMy[RM_MARKS];
static uint16_t _rmMn[RM_MARKS];             // each mark's number, as taken
static uint8_t  _rmMarks = 0;
static uint16_t _rmMarkNo = 0;               // the last number given
static uint8_t  _rmMarkBase = 0;
static bool     _rmMarkBaseValid = false;

// Range: metres per ring, the smallest whose three rings hold what must be shown.
static const float   RM_RINGS[] = { 10, 25, 50, 100, 250, 500, 1000, 2500, 5000, 10000, 25000, 50000 };
static const uint8_t RM_NRINGS  = sizeof(RM_RINGS) / sizeof(RM_RINGS[0]);
static uint8_t       _rmRing    = 4;

static inline bool _rmOnSurface() {
  return state.vesselType == type_Rover &&
         ((state.situation & (sit_Landed | sit_Splashed)) ||
          (state.radarAlt > 0.0f && state.radarAlt < ROVR_CTX_HOP_M));
}

void rovrMapClear() {
  _rmCount = 0; _rmStep = RM_STEP_M; _rmPx = _rmPy = 0.0f; _rmTrail = 0.0f; _rmLastMs = 0;
  _rmMarks = 0; _rmMarkNo = 0;
}

// The summary's MARK count (byte 9), every cycle. One mark per step, at the rover now.
void rovrMapMarks(uint8_t count) {
  if (!_rmMarkBaseValid) { _rmMarkBase = count; _rmMarkBaseValid = true; return; }
  const uint8_t steps = (uint8_t)(count - _rmMarkBase);
  _rmMarkBase = count;
  if (steps == 0 || steps > RM_MARKS) return;          // none, or a restart: a new base only
  if (_rmCount == 0) return;                           // no trail to mark (off the surface)
  for (uint8_t i = 0; i < steps; i++) {
    if (_rmMarks >= RM_MARKS) {                        // full: the oldest goes
      for (uint8_t j = 1; j < RM_MARKS; j++) { _rmMx[j - 1] = _rmMx[j]; _rmMy[j - 1] = _rmMy[j]; _rmMn[j - 1] = _rmMn[j]; }
      _rmMarks--;
    }
    _rmMx[_rmMarks] = _rmPx; _rmMy[_rmMarks] = _rmPy; _rmMn[_rmMarks] = ++_rmMarkNo;
    _rmMarks++;
  }
}

uint8_t rovrMapMarkCount() { return _rmMarks; }       // host tests

static void _rmPush(float x, float y) {
  if (_rmCount >= RM_N) {                    // halve: every other point, the start kept
    uint16_t j = 0;
    for (uint16_t i = 0; i < _rmCount; i += 2) { _rmX[j] = _rmX[i]; _rmY[j] = _rmY[i]; j++; }
    _rmCount = j;
    _rmStep *= 2.0f;
  }
  _rmX[_rmCount] = x; _rmY[_rmCount] = y; _rmCount++;
}

void rovrMapService() {
  const uint32_t now = millis();
  if (!flightScene) { rovrMapClear(); return; }
  if (!_rmOnSurface()) { _rmLastMs = 0; return; }   // paused, not cleared
  if (_rmCount == 0) { _rmPush(0.0f, 0.0f); _rmLastMs = now; return; }
  float dt = _rmLastMs ? (now - _rmLastMs) * 0.001f : 0.0f;
  _rmLastMs = now;
  if (dt > 1.0f) dt = 0.0f;                  // a pause or a gap: do not integrate across it
  const float h = sqrtf(fmaxf(0.0f, state.surfaceVel * state.surfaceVel
                                  - state.verticalVel * state.verticalVel));
  if (h > 0.05f && dt > 0.0f) {
    const float b = state.srfVelHeading * (PI / 180.0f), d = h * dt;
    _rmPx += d * sinf(b);
    _rmPy += d * cosf(b);
    _rmTrail += d;
  }
  const float dx = _rmPx - _rmX[_rmCount - 1], dy = _rmPy - _rmY[_rmCount - 1];
  if (dx * dx + dy * dy >= _rmStep * _rmStep) _rmPush(_rmPx, _rmPy);
}

// What the outer ring must hold: the target, or with none the whole trail.
static float _rmNeed() {
  if (state.targetAvailable) return fmaxf(state.tgtDistance, 8.0f);
  float m2 = 64.0f;
  for (uint16_t i = 0; i < _rmCount; i++) {
    const float dx = _rmX[i] - _rmPx, dy = _rmY[i] - _rmPy;
    m2 = fmaxf(m2, dx * dx + dy * dy);
  }
  return sqrtf(m2);
}

static void _rmPickRing() {
  const float need = _rmNeed();
  while (_rmRing + 1 < RM_NRINGS && need > 3.0f * RM_RINGS[_rmRing] * 0.97f) _rmRing++;
  while (_rmRing > 0 && need < 3.0f * RM_RINGS[_rmRing - 1] * 0.80f) _rmRing--;
}

static inline float _rmWrap360(float d) { d = fmodf(d, 360.0f); return d < 0.0f ? d + 360.0f : d; }
static inline bool _rmApOn() { return (state.rvFlags & 0x47) != 0; }   // cruise, hdg, tgt, follow

// ── Map drawing ───────────────────────────────────────────────────────────────────────
// Screen point of a map position (m east / north of the trail start).
static inline void _rmToScreen(float x, float y, float k, float &sx, float &sy) {
  sx = RM_CX + (x - _rmPx) * k;
  sy = RM_CY - (y - _rmPy) * k;
}
static inline bool _rmInMap(float sx, float sy) {
  return sx >= 2.0f && sx <= RM_DIV_X - 3 && sy >= RM_TOP + 2 && sy <= SCREEN_H - 3;
}

// Dots every 5 px along a polyline, carried across vertices so the spacing is even.
static void _rmDots(KCM_TFT &tft, float k) {
  if (_rmCount == 0) return;
  float carry = 0.0f, ax, ay, bx, by;
  _rmToScreen(_rmX[0], _rmY[0], k, ax, ay);
  for (uint16_t i = 1; i <= _rmCount; i++) {
    if (i < _rmCount) _rmToScreen(_rmX[i], _rmY[i], k, bx, by);
    else              { bx = RM_CX; by = RM_CY; }   // to where the rover is now
    const float dx = bx - ax, dy = by - ay, len = sqrtf(dx * dx + dy * dy);
    // A segment wholly off the map is skipped without walking it.
    const bool off = (fmaxf(ax, bx) < 0.0f) || (fminf(ax, bx) > RM_DIV_X)
                  || (fmaxf(ay, by) < RM_TOP) || (fminf(ay, by) > SCREEN_H);
    if (len > 0.01f && !off) {
      for (float t = carry; t <= len; t += 5.0f) {
        const float px = ax + dx * t / len, py = ay + dy * t / len;
        if (_rmInMap(px, py)) tft.fillRect((int16_t)px, (int16_t)py, 2, 2, TFT_NEON_GREEN);
      }
    }
    // Where the next dot falls, measured into the next segment.
    carry = (len < carry) ? carry - len
                          : carry + 5.0f * (floorf((len - carry) / 5.0f) + 1.0f) - len;
    ax = bx; ay = by;
  }
}

// A line from the rover along a bearing (deg true), solid or dashed, to radius r1.
static void _rmRay(KCM_TFT &tft, float brgDeg, int16_t r0, int16_t r1, uint16_t col, bool dashed) {
  const float b = brgDeg * (PI / 180.0f), s = sinf(b), c = cosf(b);
  for (int16_t r = r0; r < r1; r += dashed ? 12 : (r1 - r0)) {
    const int16_t e = dashed ? (int16_t)min((int)(r + 7), (int)r1) : r1;
    tft.drawLine(RM_CX + (int16_t)(r * s), RM_CY - (int16_t)(r * c),
                 RM_CX + (int16_t)(e * s), RM_CY - (int16_t)(e * c), col);
  }
}

static void _rmDrawRover(KCM_TFT &tft, float hdgDeg) {
  const float b = hdgDeg * (PI / 180.0f), s = sinf(b), c = cosf(b);
  auto P = [&](float fwd, float right, int16_t &x, int16_t &y) {
    x = RM_CX + (int16_t)lroundf(fwd * s + right * c);
    y = RM_CY - (int16_t)lroundf(fwd * c - right * s);
  };
  int16_t tx, ty, lx, ly, rx, ry, nx, ny;
  P(20, 0, tx, ty); P(-14, -12, lx, ly); P(-14, 12, rx, ry); P(-6, 0, nx, ny);
  tft.fillTriangle(tx, ty, lx, ly, nx, ny, TFT_WHITE);
  tft.fillTriangle(tx, ty, nx, ny, rx, ry, TFT_WHITE);
}

static void _rmDiamond(KCM_TFT &tft, int16_t x, int16_t y, int16_t h, uint16_t col, bool filled) {
  if (filled) {
    tft.fillTriangle(x, y - h, x - h, y, x + h, y, col);
    tft.fillTriangle(x, y + h, x - h, y, x + h, y, col);
  } else {
    tft.drawLine(x, y - h, x + h, y, col); tft.drawLine(x + h, y, x, y + h, col);
    tft.drawLine(x, y + h, x - h, y, col); tft.drawLine(x - h, y, x, y - h, col);
  }
}

static void _rmFmtDist(float m, char *buf, size_t n) {
  if (m < 1000.0f) snprintf(buf, n, "%d m", (int)lroundf(m));
  else             { char t[16]; dtostrf(m / 1000.0f, 1, m < 10000.0f ? 2 : 1, t); snprintf(buf, n, "%s km", t); }
}

static void _rmRepaint(KCM_TFT &tft) {
  tft.fillRect(0, RM_TOP, RM_DIV_X, SCREEN_H - RM_TOP, TFT_BLACK);
  const float ring = RM_RINGS[_rmRing];
  const float k = RM_R / (3.0f * ring);

  // Range rings; the inner two labelled at their tops (the outer one's label would sit
  // on the title rule, and three rings of equal step need only two).
  for (uint8_t i = 1; i <= 3; i++) tft.drawCircle(RM_CX, RM_CY, RM_R * i / 3, TFT_DARK_GREY);
  for (uint8_t i = 1; i <= 2; i++) {
    // Ring steps are round numbers, so their labels are too: "500 m", "1 km", "2.5 km".
    char b[16]; const float m = ring * i;
    if (m < 1000.0f) snprintf(b, sizeof(b), "%d m", (int)lroundf(m));
    else { char t[12]; dtostrf(m / 1000.0f, 1, (fmodf(m, 1000.0f) == 0.0f) ? 0 : 1, t); snprintf(b, sizeof(b), "%s km", t); }
    textCenter(tft, &Roboto_Black_12, RM_CX - 40, RM_CY - RM_R * i / 3 - 17, 80, 14,
               String(b), TFT_GREY, TFT_BLACK);
  }
  // North.
  textLeft(tft, &Roboto_Black_20, 10, RM_TOP + 8, 24, 24, String("N"), TFT_LIGHT_GREY, TFT_BLACK);
  tft.fillTriangle(42, RM_TOP + 12, 35, RM_TOP + 26, 49, RM_TOP + 26, TFT_LIGHT_GREY);

  _rmDots(tft, k);

  // Trail start.
  if (_rmCount > 0) {
    float sx, sy; _rmToScreen(_rmX[0], _rmY[0], k, sx, sy);
    if (_rmInMap(sx - 5, sy - 5) && _rmInMap(sx + 5, sy + 5) &&
        (fabsf(sx - RM_CX) > 6.0f || fabsf(sy - RM_CY) > 6.0f)) {
      tft.drawRect((int16_t)sx - 4, (int16_t)sy - 4, 9, 9, TFT_WHITE);
      if (_rmInMap(sx + 50, sy))
        textLeft(tft, &Roboto_Black_12, (int16_t)sx + 8, (int16_t)sy - 7, 44, 14,
                 String("START"), TFT_LIGHT_GREY, TFT_BLACK);
    }
  }

  // Marks (E-22): an orange cross, numbered, where the rover was at each MARK.
  for (uint8_t i = 0; i < _rmMarks; i++) {
    float sx, sy; _rmToScreen(_rmMx[i], _rmMy[i], k, sx, sy);
    if (!_rmInMap(sx - 6, sy - 6) || !_rmInMap(sx + 6, sy + 6)) continue;
    const int16_t x = (int16_t)sx, y = (int16_t)sy;
    for (int8_t d = -1; d <= 1; d++) {
      tft.drawLine(x - 6, y - 6 + d, x + 6, y + 6 + d, TFT_ORANGE);
      tft.drawLine(x - 6, y + 6 + d, x + 6, y - 6 + d, TFT_ORANGE);
    }
    if (_rmInMap(sx + 34, sy - 16))
      textLeft(tft, &Roboto_Black_12, x + 8, y - 18, 26, 14, String(_rmMn[i]), TFT_ORANGE, TFT_BLACK);
  }

  // Heading line, then the autopilot's held heading over it.
  _rmRay(tft, state.heading, 24, RM_R, TFT_DARK_GREEN, false);
  _rmRay(tft, state.heading + 0.25f, 24, RM_R, TFT_DARK_GREEN, false);   // 2 px wide
  if ((state.rvFlags & 0x02) != 0) {
    _rmRay(tft, state.rvHdg, 24, RM_R, TFT_SKY, true);
    const float b = state.rvHdg * (PI / 180.0f), s = sinf(b), c = cosf(b);
    auto P = [&](float r, float side, int16_t &x, int16_t &y) {
      x = RM_CX + (int16_t)lroundf(r * s + side * c); y = RM_CY - (int16_t)lroundf(r * c - side * s);
    };
    int16_t ax, ay, bx, by, cx2, cy2;
    P(RM_R - 1, 0, ax, ay); P(RM_R + 13, -9, bx, by); P(RM_R + 13, 9, cx2, cy2);
    tft.fillTriangle(ax, ay, bx, by, cx2, cy2, TFT_SKY);
  }

  // Target: exact from distance and bearing; on the outer ring, hollow, when beyond it.
  if (state.targetAvailable) {
    const float b = state.tgtHeading * (PI / 180.0f);
    float r = state.tgtDistance * k;
    const bool beyond = r > RM_R;
    if (beyond) r = RM_R;
    const int16_t x = RM_CX + (int16_t)lroundf(r * sinf(b)), y = RM_CY - (int16_t)lroundf(r * cosf(b));
    _rmDiamond(tft, x, y, 12, TFT_VIOLET, !beyond);
    const int16_t lx = (x + 18 + 34 < RM_DIV_X) ? x + 18 : x - 18 - 34;
    textLeft(tft, &Roboto_Black_16, lx, y - 9, 34, 18, String("TGT"), TFT_VIOLET, TFT_BLACK);
  }

  _rmDrawRover(tft, state.heading);
}

// ── Side column ───────────────────────────────────────────────────────────────────────
static String _rmVal[4];
static String _rmApSig;
static const char *const RM_LBL[4] = { "BRG", "HOME", "TRAIL", "DRIFT" };

static void _rmBlock(KCM_TFT &tft, uint8_t i, const String &v, uint16_t col) {
  if (v == _rmVal[i]) return;
  _rmVal[i] = v;
  const int16_t y = RM_TOP + i * RM_BLK_H + RM_LBL_H;
  tft.fillRect(RM_SX + 1, y, RM_SW - 2, RM_VAL_H, TFT_BLACK);
  textCenter(tft, &Roboto_Black_36, RM_SX, y, RM_SW, RM_VAL_H, v, col, TFT_BLACK);
}

static void _rmKeyRow(KCM_TFT &tft, int16_t y, uint8_t kind, const char *name) {
  const int16_t x = RM_SX + 18, cy = y + 11;
  switch (kind) {
    case 0: tft.fillTriangle(x + 14, cy, x, cy - 7, x, cy + 7, TFT_WHITE); break;   // rover
    case 1: for (int16_t d = 0; d < 16; d += 5) tft.fillRect(x + d, cy - 1, 2, 2, TFT_NEON_GREEN); break;
    case 2: _rmDiamond(tft, x + 7, cy, 7, TFT_VIOLET, true); break;
    case 3: tft.drawRect(x + 3, cy - 4, 9, 9, TFT_WHITE); break;
    case 4: for (int8_t d = -1; d <= 1; d++) {                                      // mark
              tft.drawLine(x + 2, cy - 5 + d, x + 12, cy + 5 + d, TFT_ORANGE);
              tft.drawLine(x + 2, cy + 5 + d, x + 12, cy - 5 + d, TFT_ORANGE);
            } break;
  }
  textLeft(tft, &Roboto_Black_16, x + 26, y + 2, RM_SW - 60, 20, String(name), KDC_LABEL_COLOR, TFT_BLACK);
}

// AUTOPILOT box while the rover autopilot drives (its targets, as NAVIGATION's box shows
// the aircraft autopilot's); otherwise the map key in the same place.
static void _rmUpdateAutopilot(KCM_TFT &tft) {
  const bool on = _rmApOn();
  const char *mode[3] = { nullptr, nullptr, nullptr };
  char val[3][16] = { "", "", "" };
  if (on) {
    uint8_t n = 0;
    if (state.rvFlags & 0x01) { mode[n] = "CRUISE"; snprintf(val[n], 16, "%.1f m/s", state.rvCruise); n++; }
    if (state.rvFlags & 0x02) { int h = (int)lroundf(_rmWrap360(state.rvHdg)) % 360;
                                mode[n] = "HDG"; snprintf(val[n], 16, "%03d\xB0", h); n++; }
    if (state.rvFlags & 0x04) { mode[n] = "TGT"; snprintf(val[n], 16, "BRG"); n++; }
    if ((state.rvFlags & 0x40) && n < 3) { mode[n] = "FOLLOW"; snprintf(val[n], 16, "%.0f m", state.rvFollowRange); n++; }
  }
  String sig = on ? "1" : "0";
  for (uint8_t i = 0; i < 3; i++) { sig += mode[i] ? mode[i] : "-"; sig += val[i]; }
  if (sig == _rmApSig) return;
  _rmApSig = sig;
  tft.fillRect(RM_SX + 1, RM_AP_Y, RM_SW - 2, RM_AP_H, TFT_BLACK);
  if (!on) {
    _rmKeyRow(tft, RM_AP_Y + 0,  0, "ROVER, HEADING LINE");
    _rmKeyRow(tft, RM_AP_Y + 22, 1, "TRAIL DRIVEN");
    _rmKeyRow(tft, RM_AP_Y + 44, 2, "TARGET");
    _rmKeyRow(tft, RM_AP_Y + 66, 3, "TRAIL START");
    _rmKeyRow(tft, RM_AP_Y + 88, 4, "MARK (EXPANSION)");
    return;
  }
  tft.drawRect(RM_SX + 8, RM_AP_Y, RM_SW - 16, RM_AP_H, TFT_DARK_GREY);
  tft.drawRect(RM_SX + 9, RM_AP_Y + 1, RM_SW - 18, RM_AP_H - 2, TFT_DARK_GREY);
  textLeft(tft, &Roboto_Black_16, RM_SX + 20, RM_AP_Y + 6, 140, 20, String("AUTOPILOT"), KDC_LABEL_COLOR, TFT_BLACK);
  int16_t y = RM_AP_Y + 28;
  for (uint8_t i = 0; i < 3; i++) {
    if (!mode[i]) continue;
    textLeft(tft, &Roboto_Black_24, RM_SX + 20, y, 120, 26, String(mode[i]), TFT_NEON_GREEN, TFT_BLACK);
    textRight(tft, &Roboto_Black_24, RM_SX + 130, y, RM_SW - 150, 26, String(val[i]), TFT_SKY, TFT_BLACK);
    y += 27;
  }
}

// ── Public entry points ───────────────────────────────────────────────────────────────
struct RmSig {
  uint8_t ring; int16_t hdg, rx, ry, tx, ty; uint16_t n; bool tgt; int16_t apHdg; uint16_t mark;
  bool operator!=(const RmSig &o) const {
    return ring != o.ring || hdg != o.hdg || rx != o.rx || ry != o.ry || tx != o.tx
        || ty != o.ty || n != o.n || tgt != o.tgt || apHdg != o.apHdg || mark != o.mark;
  }
};
static RmSig _rmSig;
static bool  _rmSigValid = false;

void chromeScreen_MAP(KCM_TFT &tft) {
  tft.drawLine(RM_DIV_X, RM_TOP, RM_DIV_X, SCREEN_H - 1, TFT_GREY);
  for (uint8_t i = 0; i < 4; i++) {
    textCenter(tft, &Roboto_Black_24, RM_SX, RM_TOP + i * RM_BLK_H + 6, RM_SW, RM_LBL_H - 6,
               String(RM_LBL[i]), KDC_LABEL_COLOR, TFT_BLACK);
    if (i) tft.drawLine(RM_SX + 12, RM_TOP + i * RM_BLK_H, CONTENT_W - 13, RM_TOP + i * RM_BLK_H, TFT_DARK_GREY);
    _rmVal[i] = String("\x01");
  }
  _rmApSig = "";
  _rmSigValid = false;
}

void drawScreen_MAP(KCM_TFT &tft) {
  _rmPickRing();
  const float k = RM_R / (3.0f * RM_RINGS[_rmRing]);
  RmSig s;
  s.ring = _rmRing;
  s.hdg  = (int16_t)lroundf(_rmWrap360(state.heading));
  s.rx   = (int16_t)lroundf(_rmPx * k);
  s.ry   = (int16_t)lroundf(_rmPy * k);
  s.tgt  = state.targetAvailable;
  s.tx   = s.tgt ? (int16_t)lroundf(fminf(state.tgtDistance * k, (float)RM_R + 1) * sinf(state.tgtHeading * (PI / 180.0f))) : 0;
  s.ty   = s.tgt ? (int16_t)lroundf(fminf(state.tgtDistance * k, (float)RM_R + 1) * cosf(state.tgtHeading * (PI / 180.0f))) : 0;
  s.n    = _rmCount;
  s.apHdg = (state.rvFlags & 0x02) ? (int16_t)lroundf(_rmWrap360(state.rvHdg)) : -1;
  s.mark  = (uint16_t)(_rmMarkNo * 32 + _rmMarks);   // a new mark, or one dropped
  if (!_rmSigValid || s != _rmSig) { _rmRepaint(tft); _rmSig = s; _rmSigValid = true; }

  char b[32];
  // BRG -- the violet diamond's number.
  if (state.targetAvailable) {
    snprintf(b, sizeof(b), "%03d\xB0", (int)lroundf(_rmWrap360(state.tgtHeading)) % 360);
    _rmBlock(tft, 0, String(b), TFT_VIOLET);
  } else _rmBlock(tft, 0, String("---"), TFT_DARK_GREY);

  // HOME -- back to the trail start, by dead reckoning.
  {
    const float d = sqrtf(_rmPx * _rmPx + _rmPy * _rmPy);
    if (_rmCount > 0 && d >= 1.0f) {
      char ds[16]; _rmFmtDist(d, ds, sizeof(ds));
      const float brg = _rmWrap360(atan2f(-_rmPx, -_rmPy) * (180.0f / PI));
      snprintf(b, sizeof(b), "%s  %03d\xB0", ds, (int)lroundf(brg) % 360);
      _rmBlock(tft, 1, String(b), TFT_DARK_GREEN);
    } else _rmBlock(tft, 1, String("---"), TFT_DARK_GREY);
  }

  // TRAIL -- distance driven.
  if (_rmCount > 0) { _rmFmtDist(_rmTrail, b, sizeof(b)); _rmBlock(tft, 2, String(b), TFT_DARK_GREEN); }
  else _rmBlock(tft, 2, String("---"), TFT_DARK_GREY);

  // DRIFT -- ground track minus heading, taken against the tail when reversing. A rover
  // sliding sideways on a slope or in low gravity is the case it is for.
  if (fabsf(state.surfaceVel) >= ROVR_MAP_DRIFT_MIN_MS) {
    float d = eadiHdgDelta(state.srfVelHeading, state.heading);
    if (d > 90.0f) d -= 180.0f; else if (d < -90.0f) d += 180.0f;
    const int di = (int)lroundf(d);
    snprintf(b, sizeof(b), "%+d\xB0", di);
    _rmBlock(tft, 3, String(b), abs(di) >= ROVR_MAP_DRIFT_WARN_DEG ? TFT_YELLOW : TFT_DARK_GREEN);
  } else _rmBlock(tft, 3, String("---"), TFT_DARK_GREY);

  _rmUpdateAutopilot(tft);
}
