/***************************************************************************************
   menu.h — the MENU key's touch menu (spec §8.3) and touch on the pages. Touch is
   secondary: nothing here flies the vessel or sends a command to the master.

   The menu (MENU opens and closes it; any other key closes it and then does its own
   work, so a key never goes unseen behind it):
     PROGRAMS  seven buttons, P00 … P91 (P35 from 0.10.0): open that page (as PROG nn ENTR) and close
     SETTINGS  key light and panel brightness (% of the master's levels), the encoder's
               direction, the NOW column, tap on rows, AUTO PROG (0.11.0); kept in EEPROM
               (settings.h)
     STATUS    firmware, the master and KSP links, keypad, touch, the key light draw;
               LAMP TEST (every key white for 3 s, under the cap); CLOSE
   On the pages, with "tap rows" on, a tap on a row moves the highlight there (as
   NOUN nn); nothing else on a page answers touch.
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum MenuButton : uint8_t {
  MB_P00, MB_P11, MB_P30, MB_P35, MB_P63, MB_P81, MB_P91,
  MB_KEY_DN, MB_KEY_UP, MB_PANEL_DN, MB_PANEL_UP, MB_ENC, MB_NOW, MB_TAP, MB_AUTO,
  MB_DEFAULTS, MB_LAMP, MB_CLOSE, MB_COUNT
};
struct MenuRect { int16_t x, y, w, h; };

void            menuService();                 // every loop(): taps, the lamp test's end
const MenuRect &menuRect(uint8_t b);
int8_t          menuHit(int16_t x, int16_t y); // the button at a point, or −1
int8_t          menuPressed();                 // the button last tapped, for TOUCH_FEEDBACK_MS (−1 none)
bool            menuLampTest();                // the lamp test is running
int8_t          menuLampKey();                 // its key lights: −1 every key, then each key in turn, −2 none
void            menuTap(int16_t x, int16_t y); // one tap, as touch.cpp reports it (the console and tests too)
