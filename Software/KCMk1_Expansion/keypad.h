/***************************************************************************************
   keypad.h — the TCA8418 keypad scanner (0x34 on the local bus; spec §7.2) and the
   encoder (spec §7.5), giving key presses as KeyIds (keys.h).
****************************************************************************************/
#pragma once
#include <Arduino.h>

bool    keypadBegin();          // reset pulse, matrix set-up; false if the TCA8418 does not answer
void    keypadService();        // read its event FIFO while INT is low; poll the encoder
bool    keypadPresent();
uint8_t keypadNext();           // the next key press (or encoder event), K_NONE when there is none
void    keypadInject(uint8_t k);   // the console's `key` command and the selftest
uint32_t keypadReleases();      // key releases seen (not used by the pages yet)
