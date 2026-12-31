/***************************************************************************************
   cl_store.h — the checklists' N/A marks on the microSD card (Expansion_Checklists.md §5).
   One file per vessel, /CHECK/<hash>.NA: magic "KCNA", layout 1, the vessel name (32
   bytes, for a check against hash collisions), the list count, one 64-bit mask per
   list, and an XOR of everything before it. A file left with no marks is deleted.
   On the host the card is a map in memory (clStoreHost* in checklist.h).
****************************************************************************************/
#pragma once
#include <Arduino.h>

bool clStoreBegin();                                    // false: no card
bool clStoreLoad(uint32_t hash, const char *name, uint64_t *masks, uint8_t n);   // false: none (masks untouched)
bool clStoreSave(uint32_t hash, const char *name, const uint64_t *masks, uint8_t n);   // false: the card failed
