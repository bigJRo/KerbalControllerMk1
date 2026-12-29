/***************************************************************************************
   ap_frames.cpp — decode the master's status frames (I2C spec §15.5). The summary
   (every cycle) refreshes the flag bytes of all five; a full frame refreshes its own
   autopilot. A frame of the wrong length for its sync byte is a framing error and is
   dropped whole.
****************************************************************************************/
#include "ap_frames.h"
#include "config.h"
#include <string.h>

static ApFrames g_f;

const ApFrames &apFrames() { return g_f; }
void apfReset() { memset(&g_f, 0, sizeof g_f); }

bool apfIngestOptions(const uint8_t *b, uint8_t n) {
  if (n != LEN_OPTIONS || b[0] != SYNC_OPTIONS) return false;
  OptionsFrame &o = g_f.options;
  o.flags = b[1]; o.reason = b[2]; o.reasonAge = b[3];
  float f[12]; memcpy(f, b + 4, sizeof f);
  o.pitch = f[0]; o.heading = f[1]; o.roll = f[2]; o.error = f[3];
  memcpy(o.set, f + 4, sizeof o.set);
  o.valid = true; o.ms = millis(); if (!o.ms) o.ms = 1;
  return true;
}
bool apfIngestWindow(const uint8_t *b, uint8_t n) {
  if (n != LEN_WINDOW || b[0] != SYNC_WINDOW) return false;
  if (b[1] == 12) {                            // the spaceplane's page (0.18.0)
    SpFrame &p = g_f.sp;
    p.phase = b[2]; p.prof = b[3]; p.engineAg = b[4]; p.intakeAg = b[5];
    float f[9]; memcpy(f, b + 8, sizeof f);
    p.climb = f[0]; p.runAlt = f[1]; p.runQ = f[2]; p.fade = f[3]; p.swSpeed = f[4]; p.zoom = f[5];
    p.accel = f[6]; p.skin = f[7]; p.q = f[8];
    p.valid = true; p.ms = millis(); if (!p.ms) p.ms = 1;
    return true;
  }
  WindowFrame &w = g_f.window;
  w.page = b[1]; w.mode = b[2]; w.side = b[3]; w.flags = b[4];
  float f[10]; memcpy(f, b + 6, sizeof f);
  w.angleAt = f[0]; w.phase = f[1]; w.phaseErr = f[2]; w.tWindow = f[3]; w.azimuth = f[4];
  w.leftover = f[5]; w.lead = f[6]; w.searched = f[7]; w.inc = f[8]; w.insertion = f[9];
  w.valid = true; w.ms = millis(); if (!w.ms) w.ms = 1;
  return true;
}
bool apfIngestTl(const uint8_t *b, uint8_t n) {
  if (n != LEN_P82 || b[0] != SYNC_P82) return false;
  TlFrame &t = g_f.tl;
  t.toga = b[1]; t.land = b[2] & 0x07; t.unstable = (b[2] & 0x80) != 0; t.item = b[3];
  float f[10]; memcpy(f, b + 4, sizeof f);
  t.vr = f[0]; t.rotate = f[1]; t.climb = f[2]; t.gearUp = f[3]; t.flare = f[4]; t.sink = f[5]; t.rwy = f[6];
  t.along = f[7]; t.cross = f[8]; t.slopeErr = f[9];
  t.valid = true; t.ms = millis(); if (!t.ms) t.ms = 1;
  return true;
}
bool apfSpFresh() { const SpFrame &p = g_f.sp; return p.valid && millis() - p.ms < 3000; }
const char *apfAscentPhaseName(uint8_t ph) {
  static const char *const N[] = { "IDLE", "VERTICAL", "GRAVITY TURN", "COAST", "CIRCULARIZE", "COMPLETE", "ABORT",
                                   "TAKEOFF", "CLIMB", "SPEED RUN", "SWITCH", "ZOOM", "WAIT" };
  return ph < sizeof N / sizeof N[0] ? N[ph] : "?";
}
bool apfTlFresh() { const TlFrame &t = g_f.tl; return t.valid && millis() - t.ms < 3000; }
bool apfWindowFresh() { const WindowFrame &w = g_f.window; return w.valid && millis() - w.ms < 3000 && (g_f.ascent.flags & ASC_WINDOW); }
bool apfOptionsFresh() { const OptionsFrame &o = g_f.options; return o.valid && millis() - o.ms < 3000; }

static void floats(float *dst, const uint8_t *src, int count) { memcpy(dst, src, 4 * count); }

bool apfIngest(const uint8_t *b, uint8_t n) {
  float f[14];
  switch (b[0]) {
    case SYNC_ASCENT: {
      if (n != LEN_ASCENT) return false;
      AscentFrame &a = g_f.ascent;
      a.flags = b[1]; a.phase = b[2]; a.prof = b[3];
      floats(f, b + 4, 9);
      a.targetAp = f[0]; a.inc = f[1]; a.loft = f[2]; a.roll = f[3]; a.maxG = f[4];
      a.cmdPitch = f[5]; a.cmdHeading = f[6]; a.cmdThrottle = f[7]; a.dynPressure = f[8];
      a.valid = true;
      break;
    }
    case SYNC_AIRCRAFT: {
      if (n != LEN_AIRCRAFT) return false;
      AircraftFrame &a = g_f.aircraft;
      a.flags = b[1]; a.pitchMode = b[2]; a.latMode = b[3]; a.thrMode = b[4]; a.reason = b[5]; a.reasonAge = b[6]; a.tl = b[7];
      floats(f, b + 8, 10);
      a.att = f[0]; a.aoa = f[1]; a.vs = f[2]; a.alt = f[3]; a.roll = f[4];
      a.hdg = f[5]; a.ias = f[6]; a.mach = f[7]; a.gs = f[8]; a.cmdThrottle = f[9];
      a.valid = true;
      break;
    }
    case SYNC_ROVER: {
      if (n != LEN_ROVER) return false;
      RoverFrame &r = g_f.rover;
      r.flags = b[1]; r.reason = b[2]; r.reasonAge = b[3];
      floats(f, b + 4, 8);
      r.cruise = f[0]; r.hdg = f[1]; r.maxSpeed = f[2]; r.maxSlope = f[3];
      r.maxRoll = f[4]; r.followRange = f[5]; r.stopDist = f[6]; r.cmdWheel = f[7];
      r.valid = true;
      break;
    }
    case SYNC_ORBITAL: {
      if (n != LEN_ORBITAL && n != LEN_ORBITAL_OLD) return false;
      OrbitalFrame &o = g_f.orbital;
      o.flags = b[1]; o.mode = b[2]; o.phase = b[3]; o.reason = b[4]; o.reasonAge = b[5]; o.sub = b[6]; o.flags2 = b[7];
      floats(f, b + 8, n == LEN_ORBITAL ? 13 : 11);
      if (n != LEN_ORBITAL) f[11] = f[12] = 0;
      o.targetAp = f[0]; o.targetPe = f[1]; o.targetInc = f[2]; o.apprRate = f[3]; o.apprDist = f[4];
      o.dvTotal = f[5]; o.dvRemaining = f[6]; o.tIgnition = f[7]; o.burnDuration = f[8];
      o.accelEst = f[9]; o.cmdThrottle = f[10]; o.caDist = f[11]; o.caTime = f[12];
      o.valid = true;
      break;
    }
    case SYNC_LANDING: {
      if (n != LEN_LANDING && n != LEN_LANDING_52 && n != LEN_LANDING_OLD) return false;
      LandingFrame &l = g_f.landing;
      l.flags = b[1]; l.mode = b[2]; l.entry = b[3] & 0x01; l.reason = b[4]; l.reasonAge = b[5]; l.accelSource = b[6];
      const uint8_t nf = (uint8_t)((n - 8) / 4);                 // 9, 11 or 14
      for (uint8_t i = nf; i < 14; i++) f[i] = 0;
      floats(f, b + 8, nf);
      l.opts = n >= LEN_LANDING_52 ? b[7] : 0; l.mainAt = f[9]; l.gearAt = f[10];
      l.tgt = n == LEN_LANDING ? (uint8_t)(b[3] & 0x3E) : 0; l.apprSpd = f[11]; l.tgtDist = f[12]; l.tgtTilt = f[13];
      l.descRate = f[0]; l.hovrAlt = f[1]; l.twr = f[2]; l.margin = f[3]; l.entryAoa = f[4];
      l.entryRoll = f[5]; l.ignitionAlt = f[6]; l.accelEst = f[7]; l.cmdThrottle = f[8];
      l.valid = true;
      break;
    }
    case SYNC_SUMMARY: {
      if (n != LEN_SUMMARY) return false;
      SummaryFrame &s = g_f.summary;
      s.ascent = b[1]; s.aircraft = b[2]; s.rover = b[3]; s.orbital = b[4]; s.landing = b[5];
      s.landingMode = b[6]; s.landingEntry = b[7]; s.ctrlGroup = b[8];
      s.valid = true;
      // The summary's flag bytes are packed by the same helpers as the full frames, so
      // they keep each autopilot's flags live while its full frame is not being sent.
      g_f.ascent.flags = s.ascent; g_f.aircraft.flags = s.aircraft; g_f.rover.flags = s.rover;
      g_f.orbital.flags = s.orbital; g_f.landing.flags = s.landing;
      g_f.landing.mode = s.landingMode; g_f.landing.entry = s.landingEntry;
      break;
    }
    default:
      return false;
  }
  g_f.lastMs[b[0] - SYNC_ASCENT] = millis();
  return true;
}
