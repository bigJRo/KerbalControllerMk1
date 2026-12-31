/***************************************************************************************
   recorder.h — the flight recorder (expansion spec E-43; design Documents/Developer/
   Expansion_Flight_Recorder.md 0.3). Expansion 0.8.0.

   Each flight, launch to recovery, with nothing to start or stop: its peaks, an event
   log, and the telemetry five times a second, on the microSD card (rec_store.h), with
   copies in RAM for P02 RECORDER's four views:

     SUMMARY   peaks and phase figures, a row each
     EVENTS    the event log, newest at the bottom
     GRAPHS    eleven quantities against mission time, the whole flight or the last
               10 minutes
     PROFILES  one quantity against another for a phase: ASCENT, ALT / SPEED, LANDING,
               RE-ENTRY, TOUCHDOWN

   It only listens: Simpit (simpit_link.h) and the autopilot frames (ap_frames.h). It
   sends nothing to KSP or to the master.
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum : uint8_t { RV_SUMMARY = 0, RV_EVENTS, RV_GRAPHS, RV_PROFILES, RV_COUNT };
enum : uint8_t { RG_ALT = 0, RG_SPEED, RG_VS, RG_APPE, RG_MACH, RG_PITCH, RG_G, RG_Q, RG_HEAT, RG_FUEL, RG_DV, RG_COUNT };
enum : uint8_t { RP_ASCENT = 0, RP_ALTSPD, RP_LANDING, RP_REENTRY, RP_TOUCHDOWN, RP_COUNT };
// The lines the graphs draw (each a min / max pair per time step)
enum : uint8_t { L_ALT = 0, L_RADAR, L_VSRF, L_VORB, L_VVERT, L_AP, L_PE, L_MACH, L_PITCH, L_CMDPITCH,
                 L_G, L_Q, L_HEAT, L_LF, L_OX, L_SF, L_MONO, L_EC, L_DVSTG, L_DVTOT, L_COUNT };
enum : uint8_t { RE_NONE = 0, RE_RECOVERED, RE_SCENE_EXIT, RE_VESSEL_CHANGE, RE_LOST };
enum : uint8_t { RCARD_OK = 0, RCARD_NONE, RCARD_FULL, RCARD_FAILED };

// A profile's point. flags: bit 0 descending (ALT / SPEED), bits 4–7 the events there, one bit each
struct RecPoint { float x, y, y2, y3; uint8_t flags; };
enum : uint8_t { RPF_DESC = 0x01, RPF_EV_STAGE = 0x10, RPF_EV_MAXQ = 0x20, RPF_EV_ATMO = 0x40, RPF_EV_TOUCH = 0x80 };

struct RecEvent { float t; char text[44]; };

static const uint8_t  REC_SUMMARY_ROWS = 13;
static const uint32_t REC_SAMPLE_MS = 200;          // five rows a second (owner, 2026-12-26)
static const uint32_t REC_SWITCH_MS = 60000;        // a vessel switch undone within this continues the flight
static const uint64_t REC_KEEP_FREE = 64ull << 20;  // oldest flights deleted to keep this free (owner, 2026-12-26)

void recInit();
void recService();                                  // every loop()
void recMark();                                     // P91's MARK (dsky.cpp)

// The page
bool        recRecording();
bool        recHasFlight();                         // recording, or a last flight to show
uint32_t    recNumber();
const char *recVessel();
float       recMissionTime();                       // s, estimated (§4)
float       recRealTime();                          // s
uint8_t     recEndReason();
const char *recEndName(uint8_t reason);
uint8_t     recCard();                              // RCARD_*
uint32_t    recStamp();                             // changes with each sample (the screen's redraw)
uint32_t    recDropped();                           // rows lost to a full write buffer

uint8_t     recView();
void        recNextView();
bool        recRecent();                            // GRAPHS: the last 10 minutes
void        recToggleRecent();
uint8_t     recRows();                              // rows of the view on screen (1 at least)

void            recSummaryRow(uint8_t r, char *name, size_t nn, char *val, size_t nv);
uint16_t        recEventCount();
const RecEvent &recEvent(uint16_t i);
void            recTimeText(float t, char *buf, size_t n);   // T+02:41, T+1:02:41

uint16_t recPairs(bool recent);
float    recPairT(bool recent, uint16_t i);
bool     recPair(bool recent, uint8_t line, uint16_t i, float &mn, float &mx);   // false: no value
const RecPoint *recProfile(uint8_t p, uint16_t &n);
bool     recProfileLive(uint8_t p);                 // being recorded now
float    recProfileRef(uint8_t p);                  // LANDING: the surface gravity; RE-ENTRY: the atmosphere's top
float    recAtmoTop();                              // the present body's, m (0 none)

void recConsole(char *args, void (*line)(const char *));   // flights, flight N summary|events|track|delete
void recDump(void (*line)(const char *));                  // the page as text (console `screen`)

#if defined(KCM_HOST)
float recDownrange();
#endif
