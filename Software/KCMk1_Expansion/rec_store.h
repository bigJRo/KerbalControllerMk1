/***************************************************************************************
   rec_store.h — the flight recorder's files on the microSD card (Expansion_Flight_
   Recorder.md §7). The recorder builds the text; this writes it.

     /FLIGHTS/INDEX.CSV          number,vessel,date,mission_s,real_s,end — one line a flight
     /FLIGHTS/0042/SUMMARY.TXT   key = value
     /FLIGHTS/0042/EVENTS.CSV
     /FLIGHTS/0042/TRACK.CSV

   On the Teensy it is the SD library on BUILTIN_SDCARD (the card the display's assets
   and the checklists' N/A files share; the loop is single-threaded, so their reads and
   these writes never interleave). On the host it is a folder on disk, with knobs for no
   card, the free space and a slow card.
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum : uint8_t { RS_EVENTS = 0, RS_TRACK = 1 };
enum : uint8_t { RS_SUMMARY = 0, RS_EVENTS_FILE, RS_TRACK_FILE };

bool     rsBegin();                                  // false: no card
uint64_t rsFreeBytes();
uint32_t rsNextNumber();                             // one more than the highest in the index (1 for none)
uint32_t rsOldest();                                 // the lowest number in the index (0 for none)
bool     rsOpenFlight(uint32_t n, const char *eventsHeader, const char *trackHeader);
size_t   rsWrite(uint8_t file, const uint8_t *b, size_t n);   // bytes taken (fewer on a slow card)
void     rsFlush();
void     rsCloseFlight();
bool     rsWriteSummary(uint32_t n, const char *text);
bool     rsIndexSet(uint32_t n, const char *line);   // adds or replaces flight n's line
bool     rsDelete(uint32_t n);                       // its folder and its index line
// The console: every index line, or a file of flight n, a line at a time
bool     rsEachIndexLine(void (*fn)(const char *));
bool     rsEachLine(uint32_t n, uint8_t which, void (*fn)(const char *));

#if defined(KCM_HOST)
void     rsHostReset(const char *dir);               // an empty card in this folder
void     rsHostCard(bool present);
void     rsHostFree(uint64_t bytes, uint64_t perDelete = 0);   // the free space reported (default 8 GB), and what a deletion frees
void     rsHostSlow(size_t bytesPerWrite);           // 0: no limit
int      rsHostFlights();                            // folders under FLIGHTS
#endif
