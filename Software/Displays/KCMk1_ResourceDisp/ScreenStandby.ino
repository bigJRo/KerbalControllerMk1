/***************************************************************************************
   ScreenStandby.ino -- Standby screen for Kerbal Controller Mk1 Resource Display
   Full-screen BMP splash — identical to the Annunciator standby screen.
   Shown when not in a KSP flight scene, or on first power-on before Simpit connects.
   In demoMode, the main screen is shown immediately and standby is bypassed.
   Triggered by SCENE_CHANGE_MESSAGE (leaving flight) in SimpitHandler.
   Exited by SCENE_CHANGE_MESSAGE (entering flight) → switchToScreen(screen_Main).
   Reads /Standby_ResourceDisp_1024x600.bmp from the SD card (3.17.0), or the shared
   /StandbySplash_1024x600.bmp when the card does not have it.
****************************************************************************************/
#include "KCMk1_ResourceDisp.h"


void drawStaticStandby(KCM_TFT &tft) {
  drawStandbySplash(tft, "/Standby_ResourceDisp_1024x600.bmp");   // own screen (3.17.0); KDC falls back to the shared one
}


void updateScreenStandby(KCM_TFT &tft) {
  (void)tft;  // nothing to update — standby is purely static
}
