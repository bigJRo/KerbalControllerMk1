/***************************************************************************************
   simpit_link.cpp — handshake, channels, inbound dispatch (simpit_link.h).
****************************************************************************************/
#include "simpit_link.h"
#include "config.h"
#include <KerbalSimpit.h>
#include <math.h>
#include <string.h>

static KerbalSimpit g_simpit(SerialUSB1);
static KspData  g_k;
static uint32_t g_lastTryMs;

const KspData &ksp() { return g_k; }
uint8_t simpitStatusFlags() { return (g_k.connected ? 0x01 : 0) | (g_k.connected && g_k.flightScene ? 0x02 : 0); }

/*-------------------------------------------------------------------------------------
  Scene and vessel
-------------------------------------------------------------------------------------*/
static void clearTelemetry() {
  g_k.altValid = g_k.velValid = g_k.airValid = g_k.apsValid = g_k.orbValid = false;
  g_k.rotValid = g_k.nodeValid = g_k.tgtValid = g_k.dvValid = g_k.burnValid = false;
  g_k.atmoValid = g_k.heatValid = false; g_k.resValid = 0;
  g_k.hasTarget = false;
  g_k.cagValid = false;
}

static void enterFlight() {
  g_k.flightScene = true;
  g_simpit.requestMessageOnChannel(0);             // every channel at once, not on its next change
}

static void copyText(char *dst, size_t n, const byte *msg, byte size) {
  size_t k = size < n - 1 ? size : n - 1;
  for (size_t i = 0; i < k; i++) dst[i] = (msg[i] >= 32 && msg[i] < 127) ? (char)msg[i] : '?';   // the panel fonts are ASCII
  dst[k] = 0;
}

// A unit vector from a navball heading and pitch (east, north, up)
static void dirUnit(float hdg, float pit, float v[3]) {
  float h = hdg * (float)DEG_TO_RAD, p = pit * (float)DEG_TO_RAD;
  v[0] = cosf(p) * sinf(h); v[1] = cosf(p) * cosf(h); v[2] = sinf(p);
}

/*-------------------------------------------------------------------------------------
  Inbound: one row per channel with the payload size it must have. Text channels
  (vessel name, SOI) take any size. A wrong size is counted and dropped.
-------------------------------------------------------------------------------------*/
typedef void (*InboundFn)(const byte *msg, byte size);

static void onScene(const byte *m, byte) {
  if (m[0] == 0) enterFlight();
  else { g_k.flightScene = false; clearTelemetry(); }
}
static void onVesselChange(const byte *m, byte) {
  if (m[0] == 1) { clearTelemetry(); g_simpit.requestMessageOnChannel(0); }   // switched: the old vessel's data is not this one's
}
static void onFlightStatus(const byte *m, byte) {
  flightStatusMessage fs; memcpy(&fs, m, sizeof fs);
  g_k.situation = fs.vesselSituation; g_k.vesselType = fs.vesselType; g_k.hasTarget = fs.hasTarget();
  g_k.flightFlags = fs.flightStatusFlags; g_k.warp = fs.currentTWIndex; g_k.stage = fs.currentStage;
  g_k.crewCount = fs.crewCount; g_k.crewCapacity = fs.crewCapacity; g_k.commNet = fs.commNetSignalStrenghPercentage;
  g_k.controlLevel = fs.getControlLevel(); g_k.recoverable = fs.isRecoverable();
  g_k.statusRx++;
  if (!g_k.hasTarget) g_k.tgtValid = false;
  if (!g_k.flightScene) enterFlight();             // booted into a flight in progress
}
static void onName(const byte *m, byte n) { copyText(g_k.vesselName, sizeof g_k.vesselName, m, n); g_k.nameRx++; }
static void onSoi(const byte *m, byte n)  { copyText(g_k.soi, sizeof g_k.soi, m, n); }
static void onAlt(const byte *m, byte) { altitudeMessage a; memcpy(&a, m, sizeof a); g_k.altitude = a.sealevel; g_k.radarAlt = a.surface; g_k.altValid = true; }
static void onVel(const byte *m, byte) { velocityMessage v; memcpy(&v, m, sizeof v); g_k.orbitalVel = v.orbital; g_k.surfaceVel = v.surface; g_k.verticalVel = v.vertical; g_k.velValid = true; }
static void onAir(const byte *m, byte) { airspeedMessage a; memcpy(&a, m, sizeof a); g_k.ias = a.IAS; g_k.mach = a.mach; g_k.gForce = a.gForces; g_k.airValid = true; }
static void onAps(const byte *m, byte) { apsidesMessage a; memcpy(&a, m, sizeof a); g_k.apoapsis = a.apoapsis; g_k.periapsis = a.periapsis; g_k.apsValid = true; }
static void onApsTime(const byte *m, byte) { apsidesTimeMessage a; memcpy(&a, m, sizeof a); g_k.timeToAp = a.apoapsis; g_k.timeToPe = a.periapsis; }
static void onOrbit(const byte *m, byte) {
  orbitInfoMessage o; memcpy(&o, m, sizeof o);
  g_k.inclination = o.inclination; g_k.eccentricity = o.eccentricity; g_k.period = o.period; g_k.sma = o.semiMajorAxis;
  g_k.lan = o.longAscendingNode; g_k.argPe = o.argPeriapsis; g_k.trueAnomaly = o.trueAnomaly; g_k.meanAnomaly = o.meanAnomaly;
  g_k.orbValid = true;
}
static void onRot(const byte *m, byte) {
  vesselPointingMessage r; memcpy(&r, m, sizeof r);
  g_k.heading = r.heading; g_k.pitch = r.pitch; g_k.roll = r.roll;
  g_k.srfVelHeading = r.surfaceVelocityHeading; g_k.srfVelPitch = r.surfaceVelocityPitch;
  g_k.obtVelHeading = r.orbitalVelocityHeading; g_k.obtVelPitch = r.orbitalVelocityPitch; g_k.rotValid = true;
}
static void onNode(const byte *m, byte) {
  maneuverMessage n; memcpy(&n, m, sizeof n);
  g_k.nodeTime = n.timeToNextManeuver; g_k.nodeDv = n.deltaVNextManeuver; g_k.nodeDuration = n.durationNextManeuver;
  g_k.nodeHeading = n.headingNextManeuver; g_k.nodePitch = n.pitchNextManeuver;
  g_k.nodeValid = n.deltaVNextManeuver > 0.0f || n.timeToNextManeuver != 0.0f;
}
static void onTarget(const byte *m, byte) {
  targetMessage t; memcpy(&t, m, sizeof t);
  g_k.tgtDistance = t.distance; g_k.tgtSpeed = t.velocity; g_k.tgtHeading = t.heading; g_k.tgtPitch = t.pitch;
  g_k.tgtVelHeading = t.velocityHeading; g_k.tgtVelPitch = t.velocityPitch;
  // Simpit sends the relative speed's magnitude: projected on the line of sight it is
  // the closure rate, negative while closing (the InfoDisp's rule, SimpitHandler.ino)
  float v[3], d[3];
  dirUnit(t.velocityHeading, t.velocityPitch, v);
  dirUnit(t.heading, t.pitch, d);
  g_k.tgtClosure = -t.velocity * (v[0] * d[0] + v[1] * d[1] + v[2] * d[2]);
  g_k.tgtValid = true;
}
static void onDv(const byte *m, byte) { deltaVMessage d; memcpy(&d, m, sizeof d); g_k.stageDv = d.stageDeltaV; g_k.totalDv = d.totalDeltaV; g_k.dvValid = true; }
static void onBurn(const byte *m, byte) { burnTimeMessage b; memcpy(&b, m, sizeof b); g_k.stageBurn = b.stageBurnTime; g_k.totalBurn = b.totalBurnTime; g_k.burnValid = true; }

static void onAtmo(const byte *m, byte) {
  atmoConditionsMessage a; memcpy(&a, m, sizeof a);
  g_k.airDensity = a.airDensity; g_k.inAtmo = a.isVesselInAtmosphere(); g_k.atmoValid = true;
}
static void onTemp(const byte *m, byte) {
  tempLimitMessage t; memcpy(&t, m, sizeof t);
  g_k.heatPct = t.tempLimitPercentage > t.skinTempLimitPercentage ? t.tempLimitPercentage : t.skinTempLimitPercentage;
  g_k.heatValid = true;
}
static void onRes(uint8_t i, const byte *m) {
  resourceMessage r; memcpy(&r, m, sizeof r);
  g_k.resTotal[i] = r.total; g_k.resAvail[i] = r.available; g_k.resValid |= (uint8_t)(1u << i);
}
static void onCag(const byte *m, byte) { memcpy(g_k.cag, m, sizeof g_k.cag); g_k.cagValid = true; }   // 0.11.0: V26, V38
static void onLf(const byte *m, byte)   { onRes(KspData::RES_LF, m); }
static void onOx(const byte *m, byte)   { onRes(KspData::RES_OX, m); }
static void onSf(const byte *m, byte)   { onRes(KspData::RES_SF, m); }
static void onMono(const byte *m, byte) { onRes(KspData::RES_MONO, m); }
static void onEc(const byte *m, byte)   { onRes(KspData::RES_EC, m); }

struct InboundRow { byte type; byte size; InboundFn fn; };   // size 0: any (text)
static const InboundRow kInbound[] = {
  { SCENE_CHANGE_MESSAGE,  1,                             onScene },
  { VESSEL_CHANGE_MESSAGE, 1,                             onVesselChange },
  { FLIGHT_STATUS_MESSAGE, sizeof(flightStatusMessage),   onFlightStatus },
  { VESSEL_NAME_MESSAGE,   0,                             onName },
  { SOI_MESSAGE,           0,                             onSoi },
  { ALTITUDE_MESSAGE,      sizeof(altitudeMessage),       onAlt },
  { VELOCITY_MESSAGE,      sizeof(velocityMessage),       onVel },
  { AIRSPEED_MESSAGE,      sizeof(airspeedMessage),       onAir },
  { APSIDES_MESSAGE,       sizeof(apsidesMessage),        onAps },
  { APSIDESTIME_MESSAGE,   sizeof(apsidesTimeMessage),    onApsTime },
  { ORBIT_MESSAGE,         sizeof(orbitInfoMessage),      onOrbit },
  { ROTATION_DATA_MESSAGE, sizeof(vesselPointingMessage), onRot },
  { MANEUVER_MESSAGE,      sizeof(maneuverMessage),       onNode },
  { TARGETINFO_MESSAGE,    sizeof(targetMessage),         onTarget },
  { DELTAV_MESSAGE,        sizeof(deltaVMessage),         onDv },
  { BURNTIME_MESSAGE,      sizeof(burnTimeMessage),       onBurn },
  { ATMO_CONDITIONS_MESSAGE, sizeof(atmoConditionsMessage), onAtmo },   // 0.8.0: the recorder
  { TEMP_LIMIT_MESSAGE,    sizeof(tempLimitMessage),      onTemp },
  { CAGSTATUS_MESSAGE,     sizeof(cagStatusMessage),      onCag },   // 0.11.0: the verbs' action groups
  { LF_MESSAGE,            sizeof(resourceMessage),       onLf },
  { OX_MESSAGE,            sizeof(resourceMessage),       onOx },
  { SF_MESSAGE,            sizeof(resourceMessage),       onSf },
  { MONO_MESSAGE,          sizeof(resourceMessage),       onMono },
  { ELECTRIC_MESSAGE,      sizeof(resourceMessage),       onEc },
};
static const uint8_t kInboundN = sizeof kInbound / sizeof kInbound[0];

static void inbound(byte type, byte msg[], byte size) {
  g_k.lastRxMs = millis();
  g_k.rxCount++;
  for (uint8_t i = 0; i < kInboundN; i++) {
    if (kInbound[i].type != type) continue;
    if ((kInbound[i].size && size != kInbound[i].size) || (!kInbound[i].size && size == 0) || size == 0) { g_k.rxBad++; return; }
    kInbound[i].fn(msg, size);
    return;
  }
}

/*-------------------------------------------------------------------------------------
  Link
-------------------------------------------------------------------------------------*/
void simpitInit() {
  SerialUSB1.begin(115200);
  memset(&g_k, 0, sizeof g_k);
  g_lastTryMs = millis() - SIMPIT_RETRY_MS;        // the first attempt on the first pass
}

static void attempt() {
  g_k.attempts++;
  g_lastTryMs = millis();
  if (!g_simpit.init()) return;
  g_k.connected = true;
  g_k.flightScene = false;
  g_k.lastRxMs = millis();
  clearTelemetry();
  g_simpit.inboundHandler(inbound);
  for (uint8_t i = 0; i < kInboundN; i++) g_simpit.registerChannel(kInbound[i].type);
  g_simpit.requestMessageOnChannel(0);
}

void simpitService() {
  uint32_t now = millis();
  if (!g_k.connected) {
    if (!SerialUSB1) return;                        // no program has the port open
    if (now - g_lastTryMs >= SIMPIT_RETRY_MS) attempt();
    return;
  }
  g_simpit.update();
  if (!SerialUSB1 || (g_k.flightScene && now - g_k.lastRxMs >= SIMPIT_REHANDSHAKE_MS)) {
    g_k.connected = false;                          // KSP closed the port, or went silent in flight
    g_k.flightScene = false;
    clearTelemetry();
    g_lastTryMs = now - SIMPIT_RETRY_MS;
  }
}
