/***************************************************************************************
   ScreenStandby.ino -- Standby screen for Kerbal Controller Mk1 Annunciator
   Full-screen splash BMP -- no dynamic content.
****************************************************************************************/
#include "KCMk1_Annunciator.h"



/***************************************************************************************
   STATIC CHROME -- draw once on screen entry
****************************************************************************************/
void drawStaticStandby(KCM_TFT &tft) {
  drawStandbySplash(tft, "/Standby_Annunciator_1024x600.bmp");   // own screen (3.12.0); KDC falls back to the shared one
}


/***************************************************************************************
   UPDATE PASS -- nothing to update on standby
****************************************************************************************/
void updateScreenStandby(KCM_TFT &tft) {
  (void)tft;
}
