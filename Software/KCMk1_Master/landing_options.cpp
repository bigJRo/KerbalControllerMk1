/***************************************************************************************
   landing_options.cpp — AUTO CHUTE and AUTO GEAR (E-39). See landing_options.h.
****************************************************************************************/
#include "landing_options.h"
#include "flight_rules.h"
#include "panels.h"
#include "switches.h"
#include "state.h"
#include "config.h"
#include "debug.h"
#include "ksp_out.h"
#include <KerbalSimpit.h>
#include <stdlib.h>
#include <string.h>

static bool  lo_chute, lo_gear, lo_drogueFired, lo_mainFired, lo_gearFired, lo_waitSafe, lo_gearSupp;
static bool  lo_gearSeen;                         // KSP has reported the gear down since AUTO GEAR lowered it
static float lo_mainAt, lo_gearAt;
static uint8_t lo_sit;
static bool  lo_wasDown;                          // on the ground at the last update
static float lo_radar, lo_vSurf, lo_vVert, lo_rho;
static bool  lo_inAtmo, lo_haveAlt, lo_haveVel;

static bool onGround() { return lo_sit == KSP_SIT_LANDED || lo_sit == KSP_SIT_SPLASHED || lo_sit == KSP_SIT_PRELAUNCH; }

void loInit() {
  lo_chute = lo_gear = lo_drogueFired = lo_mainFired = lo_gearFired = lo_waitSafe = false;
  if (lo_gearSupp) switchErrSuppress(SW_GEAR, SUPP_AUTO_GEAR, false);
  lo_gearSupp = false;
  lo_mainAt = LO_MAIN_AT_DEFAULT; lo_gearAt = LO_GEAR_AT_DEFAULT;
  lo_sit = 0; lo_wasDown = false;
  lo_radar = lo_vSurf = lo_vVert = lo_rho = 0; lo_inAtmo = lo_haveAlt = lo_haveVel = false;
}

bool loArmChute(bool on) {
  if (on && !g_panel.apArm) { dbg(DBG_AP, "AUTO CHUTE refused: A/P INHIB"); return false; }
  if (on) { lo_drogueFired = lo_mainFired = false; }
  lo_chute = on; lo_waitSafe = false;
  dbg(DBG_AP, "AUTO CHUTE %s", on ? "armed" : "off");
  return true;
}

bool loArmGear(bool on) {
  if (on && !g_panel.apArm) { dbg(DBG_AP, "AUTO GEAR refused: A/P INHIB"); return false; }
  if (on) lo_gearFired = false;
  lo_gear = on;
  dbg(DBG_AP, "AUTO GEAR %s", on ? "armed" : "off");
  return true;
}

bool loSetMainAt(float m) { if (!(m >= LO_MAIN_AT_MIN && m <= LO_MAIN_AT_MAX)) return false; lo_mainAt = m; return true; }
bool loSetGearAt(float m) { if (!(m >= LO_GEAR_AT_MIN && m <= LO_GEAR_AT_MAX)) return false; lo_gearAt = m; return true; }

void loDisarmAll() {
  if (lo_chute || lo_gear) dbg(DBG_AP, "AUTO CHUTE / GEAR disarmed");
  lo_chute = lo_gear = lo_waitSafe = false;
}

bool    loAnyArmed() { return lo_chute || lo_gear; }
float   loMainAt()   { return lo_mainAt; }
float   loGearAt()   { return lo_gearAt; }
uint8_t loFlags() {
  return (uint8_t)((lo_chute ? LO_CHUTE_ARMED : 0) | (lo_drogueFired ? LO_DROGUE_FIRED : 0) | (lo_mainFired ? LO_MAIN_FIRED : 0) |
                   (lo_gear ? LO_GEAR_ARMED : 0) | (lo_gearFired ? LO_GEAR_FIRED : 0) | (lo_chute && lo_waitSafe ? LO_CHUTE_SAFE : 0));
}

static bool gearDown() { return (g_vessel.actions & GEAR_ACTION) != 0; }

void loUpdate() {
  // The GEAR exception ends when the switch and the vessel agree again, or the gear went up.
  if (lo_gearSupp && gearDown()) lo_gearSeen = true;
  if (lo_gearSupp && ((switchKnown(SW_GEAR) && switchOn(SW_GEAR)) || (lo_gearSeen && !gearDown()))) {
    lo_gearSupp = lo_gearSeen = false; switchErrSuppress(SW_GEAR, SUPP_AUTO_GEAR, false);
  }
  bool down = onGround();
  if (down && !lo_wasDown && loAnyArmed()) { dbg(DBG_AP, "AUTO CHUTE / GEAR: touchdown"); loDisarmAll(); }
  lo_wasDown = down;
  if (down || !lo_haveAlt || !lo_haveVel) return;
  bool descending = lo_vVert < 0.0f;

  if (lo_chute) {
    lo_waitSafe = !g_panel.chuteArm;
    if (!lo_waitSafe && descending && lo_inAtmo) {
      uint8_t env = frChuteEnvelope(lo_inAtmo, lo_rho, lo_vSurf);
      if (!lo_drogueFired && env >= FR_CHUTE_YELLOW) {
        if (vehicleChuteState(CHUTE_DROGUE) == 0) vehicleChuteDeploy(CHUTE_DROGUE);   // one already out is left alone
        lo_drogueFired = true;
      }
      if (!lo_mainFired && env == FR_CHUTE_GREEN && lo_radar < lo_mainAt) {
        if (vehicleChuteState(CHUTE_MAIN) == 0) vehicleChuteDeploy(CHUTE_MAIN);
        lo_mainFired = true;
        lo_chute = false;                         // done: the main is the last
        dbg(DBG_AP, "AUTO CHUTE done");
      }
    }
  }

  if (lo_gear && lo_vVert < -LO_GEAR_SINK && lo_radar < lo_gearAt) {
    if (!gearDown()) {
      kspActionGroup(GEAR_ACTION, true);
      if (!(switchKnown(SW_GEAR) && switchOn(SW_GEAR))) { lo_gearSupp = true; lo_gearSeen = false; switchErrSuppress(SW_GEAR, SUPP_AUTO_GEAR, true); }
    }
    lo_gearFired = true; lo_gear = false;
    dbg(DBG_AP, "AUTO GEAR done");
  }
}

void loVesselChanged() {
  loDisarmAll();
  lo_drogueFired = lo_mainFired = lo_gearFired = false;
  if (lo_gearSupp) { lo_gearSupp = false; switchErrSuppress(SW_GEAR, SUPP_AUTO_GEAR, false); }
  lo_haveAlt = lo_haveVel = false;
}

void loIngestFlightStatus(uint8_t situation) { lo_sit = situation; }
void loIngestAltitude(float surface) { lo_radar = surface; lo_haveAlt = true; }
void loIngestVelocity(float surface, float vertical) { lo_vSurf = surface; lo_vVert = vertical; lo_haveVel = true; }
void loIngestAtmo(float airDensity, bool inAtmosphere) { lo_rho = airDensity; lo_inAtmo = inAtmosphere; }

bool loConsoleLine(const char *line) {
  char w[12] = ""; float v = 0;
  const char *p = line; while (*p == ' ') p++;
  int n = 0; while (*p && *p != ' ' && n < 11) w[n++] = *p++;
  w[n] = 0; bool hasV = false;
  while (*p == ' ') p++;
  if (*p) { v = (float)atof(p); hasV = true; }
  if (!strcasecmp(w, "CHUTE") && hasV) return loArmChute(v != 0);
  if (!strcasecmp(w, "GEAR") && hasV)  return loArmGear(v != 0);
  if (!strcasecmp(w, "MAIN") && hasV)  return loSetMainAt(v);
  if (!strcasecmp(w, "GEARAT") && hasV) return loSetGearAt(v);
  if (!strcasecmp(w, "STATUS") || !*w) {
    dbg(DBG_AP, "AUTO CHUTE %s%s%s%s MAIN AT %d m; AUTO GEAR %s%s GEAR AT %d m",
        lo_chute ? "ARMED" : "OFF", lo_waitSafe && lo_chute ? " (CHUTE SAFE)" : "", lo_drogueFired ? " drogue fired" : "",
        lo_mainFired ? " main fired" : "", (int)lo_mainAt, lo_gear ? "ARMED" : "OFF", lo_gearFired ? " fired" : "", (int)lo_gearAt);
    return true;
  }
  return false;
}
