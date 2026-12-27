/***************************************************************************************
   KCMk1_Expansion — Expansion Module firmware (Teensy 4.1 on the Expansion Main Board
   KC-01-2702 Rev B), the controller's autopilot console.

   Spec: Documents/Developer/Expansion_Module_Spec.md. Protocol with the master:
   I2C_Protocol_Specification.md §15.5 (EXT bus, target 0x15 on Wire2).

   Board settings: Teensy 4.1, USB Type "Dual Serial" (Serial is the console, SerialUSB1
   the Simpit link), CPU 600 MHz. Libraries: WS2812Serial (Teensyduino), KerbalSimpit;
   the displays' KerbalDisplayCommon,
   KCM_Display and KCMk1_SystemConfig (Software/Displays/libraries) with their
   TeensyRA8876-8080, TeensyRA8876-GFX-Common and ILI9341_fonts (PORTING_7inch_TFT.md).

   This tab holds setup() and loop() only. Each part is its own .cpp / .h pair, so the
   host build (tools/host_build.py) compiles them as the IDE does.

   Milestone 1 (0.1.0): the EXT target (status read, command queue, CONTROL, BACKLIGHT,
   status frames, the boot hold, MASTER SILENT, RST), the keypad (TCA8418) and the
   encoder, the key lights under the 0.9 A cap, and the autopilot pages' keypad logic
   (§7.6), with the page as text on the console.
   Milestone 2 (0.2.0): the 7" display pages (§8.2), screen.cpp.
   Milestone 3 (0.3.0): the Simpit link (§6), simpit_link.cpp: the status flags, the
   pages' NOW column and the vessel on the status strip.
   Milestone 4 (0.4.0): the touch menu (§8.3): touch.cpp, menu.cpp, settings.cpp.
   Milestone 5 (0.5.0): the expansion programs (§4.5, E-15): P20 ORBIT DATA, P21
   MANEUVER, P40 TRANSFER, P41 TARGET, programs.cpp.

   Licensed under the GNU General Public License v3.0 (GPL-3.0).
   Written for Jeb's Controller Works.
****************************************************************************************/
#include "config.h"
#include "ext_target.h"
#include "ap_frames.h"
#include "keypad.h"
#include "keys.h"
#include "key_leds.h"
#include "dsky.h"
#include "console.h"
#include "screen.h"
#include "simpit_link.h"
#include "settings.h"
#include "touch.h"
#include "menu.h"
#include "programs.h"

static uint32_t g_lastLedMs;

static void serviceInputs() {
  keypadService();
  for (uint8_t k = keypadNext(); k != K_NONE; k = keypadNext()) dskyKey(k);
}

static void publishStatus() {
  extSetStatus(simpitStatusFlags(), extReleased() ? dskyProgram() : 0xFF);   // no demo mode yet
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_RST, INPUT_PULLUP);
  pinMode(PIN_EXT_INT_2, INPUT_PULLUP);
  settingsBegin();
  apfReset();
  dskyInit();
  ledsBegin();
  keypadBegin();
  touchBegin();
  extTargetBegin();
  screenBegin();
  simpitInit();
  // The boot hold (I2C spec §15.5): wait for the master's first PROCEED, as the 7"
  // displays do. The target answers status reads meanwhile (program 0xFF, not released).
  while (!STANDALONE_TEST && !extReleased()) {
    extTargetService();
    publishStatus();
    consoleService();
    simpitService();
    screenBoot(extMasterSilent() ? "WAITING FOR THE MASTER" : "WAITING FOR PROCEED");
    delay(1);
  }
  publishStatus();
}

void loop() {
  extTargetService();
  serviceInputs();
  touchService();
  menuService();
  dskyService();
  publishStatus();
  uint32_t now = millis();
  if (now - g_lastLedMs >= LED_FRAME_MS) { g_lastLedMs = now; ledsShow((uint8_t)(extBacklightPct() * settings().keyPct / 100)); }
  consoleService();
  simpitService();
  progService();
  settingsService();
  screenService();
}
