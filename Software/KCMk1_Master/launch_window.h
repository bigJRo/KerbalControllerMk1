/***************************************************************************************
   launch_window — Kerbal Controller Mk1 (Master Teensy 4.1), 0.23.0

   The LAUNCH WINDOW for the ascent autopilot (expansion spec E-37,
   Expansion_Autopilot_Modes.md §9). On the pad, with a target set: when the launch
   site passes under the target's orbital plane (PLANE), or under it with the target a
   set angle ahead (PHASE), and the azimuth and inclination that put the vessel in that
   plane. The ascent autopilot waits for it in its WAIT phase (ascent_autopilot.cpp).

   Everything is worked from what the master already receives: the site's latitude and
   the body's spin from the vessel's own "orbit" on the pad, the target's position and
   velocity from TARGETINFO added to the vessel's, the body's GM from body_params.

   Licensed under the GNU General Public License v3.0 (GPL-3.0).
   Written for Jeb's Controller Works.
****************************************************************************************/
#ifndef LAUNCH_WINDOW_H
#define LAUNCH_WINDOW_H

#include <Arduino.h>

enum : uint8_t { LW_OFF = 0, LW_AN = 1, LW_DN = 2, LW_AUTO = 3 };   // SET_WINDOW's payload
enum : uint8_t { LW_PLANE = 0, LW_PHASE = 1 };                       // SET_WINDOW_MODE's payload
// The 0xA1 frame's flags (byte 4)
enum : uint8_t { LWF_ON = 0x01, LWF_DN = 0x02, LWF_NOPASS = 0x04, LWF_PHASE = 0x08, LWF_NOPHASE = 0x10,
                 LWF_ANYTIME = 0x20, LWF_LATE = 0x40, LWF_VALID = 0x80 };

struct LwInput {                 // a snapshot on the pad
  double latitude, omega;        // rad, rad/s (from the pad orbit)
  double rSite;                  // m from the body's centre
  double mu;                     // m^3/s^2
  double rt[3], vt[3];           // the target's position and velocity from the body's centre, local E, N, U at t = 0
};
struct LwPlan {
  bool   valid, dn, noPass, anyTime, noPhase;
  double tWindow;                // s from the snapshot to the plane pass chosen
  float  azimuth, inc;           // deg: the launch azimuth there, the target's inclination
  float  leftover;               // deg: the inclination left over (NO PASS), else 0
  float  angleAt, phaseErr;      // deg: the target ahead of the site at the window; less PHASE (PHASE mode)
  uint16_t searched;             // windows looked at
  float  latitude;               // deg: the site's (for the ascent's azimuth law)
};

// The solver, pure (exposed for the selftest). side: LW_AUTO the nearer / first found, LW_AN, LW_DN.
// tMin: windows before it are skipped (the lead). phaseDeg used in PHASE mode.
bool  lwSolve(const LwInput &in, uint8_t mode, uint8_t side, double tMin, float phaseDeg, LwPlan &out);
// The target's angle ahead of the site (deg) at t, the Kepler propagation (exposed for the selftest)
float lwAngleAhead(const LwInput &in, double t);
// The site's up vector at t in the t = 0 frame (exposed for the selftest)
void  lwUp(const LwInput &in, double t, double up[3]);
// The site from the pad orbit: latitude (rad) and spin (rad/s)
void  lwSite(float incDeg, float argPeDeg, float trueAnomRad, float vOrb, float rSite, double *lat, double *omega);

void     lwInit();
bool     lwSetWindow(uint8_t v);      // LW_OFF / AN / DN / AUTO
bool     lwSetMode(uint8_t m);
bool     lwSetPhase(float deg);       // -180..180
bool     lwSetLead(float s);          // -300..300
uint8_t  lwWindow();
uint8_t  lwMode();
float    lwPhase();
float    lwLead();
bool     lwOn();

const LwPlan &lwGetPlan();
float    lwTimeToLaunch();            // s: the window less LEAD, from now (frozen plans count on the wall clock)
float    lwTimeToWindow();
void     lwFreeze(bool on);           // the last 30 s: the plan held
bool     lwOnGround();
bool     lwHasTarget();
void     lwNoteLate(bool late, float s);
void     lwNoteInsertion(float aheadDeg);
float    lwAheadNow();                // deg: the target ahead of the vessel now, in its plane (at insertion)
uint8_t  lwFlags();
void     lwUpdate();                  // every loop(): remakes the plan (1 s PLANE, 10 s PHASE) unless frozen
uint8_t  lwBuildFrame(uint8_t *f);    // the 0xA1 frame for P11 (LW_FRAME_LEN)
bool     lwConsoleLine(const char *line);

static const uint8_t LW_SYNC = 0xA1, LW_FRAME_LEN = 46;

// Telemetry
void lwIngestFlightStatus(uint8_t situation, bool hasTarget);
void lwIngestOrbit(float incDeg, float argPeDeg, float trueAnomRad);
void lwIngestVelocity(float orbital);
void lwIngestAltitude(float sealevel);
void lwIngestBody(float radius, float gravity);
void lwIngestAttitude(float obtVelHeading, float obtVelPitch);
void lwIngestTarget(bool available, float distance, float velocity, float heading, float pitch, float velHeading, float velPitch);
void lwVesselChanged();

#endif
