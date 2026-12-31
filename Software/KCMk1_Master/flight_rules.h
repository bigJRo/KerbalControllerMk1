/********************************************************************************************************************************
  Flight Rules — Kerbal Controller Mk1 (shared)

  The chute envelope by dynamic pressure, in one place for the master (E-39 AUTO CHUTE) and the displays: q = 0.5 rho v^2
  against two body-independent limits. A chute's structural limit is a force, so expressing it as q makes the safe deploy
  speed altitude-correct by itself. Calibrated to KSP's Kerbin sea-level safe speeds (~250 m/s main, ~500 m/s drogue) at
  rho0 ~= 1.225 kg/m^3. The Annunciator's CW_CHUTE_ENV, the Information Display's chute status and the expansion's CHUTE FAST
  caution use the same two limits (KCMk1_SystemConfig.h keeps the names; the master's host build checks the values agree).

  Header-only, like body_params.h: the master keeps a copy in its sketch folder, checked against this one by its host build.

  Licensed under the GNU General Public License v3.0 (GPL-3.0).
  Written for Jeb's Controller Works.
********************************************************************************************************************************/
#ifndef KC_FLIGHT_RULES_H
#define KC_FLIGHT_RULES_H

#include <math.h>
#include <stdint.h>

#ifndef KCM_CHUTE_MAIN_MAX_Q
#define KCM_CHUTE_MAIN_MAX_Q     38300.0f  // main rips above this q (Pa)   ~250 m/s @ Kerbin SL
#endif
#ifndef KCM_CHUTE_DROGUE_MAX_Q
#define KCM_CHUTE_DROGUE_MAX_Q  153000.0f  // drogue rips above this q (Pa) ~500 m/s @ Kerbin SL
#endif

// Dynamic pressure, Pa.
static inline float frDynPressure(float rho, float v) { return 0.5f * rho * v * v; }

// The fastest safe deployment for a chute of the given max q at this air density, m/s; effectively unlimited in near vacuum.
static inline float frChuteSafeSpeed(float maxQ, float rho) { return (rho > 1e-6f) ? sqrtf(2.0f * maxQ / rho) : 1.0e6f; }

// OFF outside the atmosphere, RED above the drogue limit, YELLOW the drogue only, GREEN both safe.
enum : uint8_t { FR_CHUTE_OFF = 0, FR_CHUTE_RED, FR_CHUTE_YELLOW, FR_CHUTE_GREEN };
static inline uint8_t frChuteEnvelope(bool inAtmo, float rho, float v) {
  if (!inAtmo) return FR_CHUTE_OFF;
  float q = frDynPressure(rho, v);
  if (q > KCM_CHUTE_DROGUE_MAX_Q) return FR_CHUTE_RED;
  if (q > KCM_CHUTE_MAIN_MAX_Q)   return FR_CHUTE_YELLOW;
  return FR_CHUTE_GREEN;
}

#endif  // KC_FLIGHT_RULES_H
