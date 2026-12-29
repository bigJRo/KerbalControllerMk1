/***************************************************************************************
   console.cpp — a line console on Serial (any baud). Commands:
     help                 the list
     status               version, boot hold, master link, queue, frames, keypad, lights
     screen               the page as text (until the display pages are drawn)
     key NAME [NAME …]    press keys by name: OPS 8 1 PRO, ITEM 2 + 1 2 0 EXEC, ENC+, ENC-, ENC, RESUME …
     flights              the recorder's index (0.8.0)
     flight N summary|events|track|delete   a flight's file, between --- BEGIN and --- END
****************************************************************************************/
#include "console.h"
#include "simpit_link.h"
#include "touch.h"
#include "menu.h"
#include "settings.h"
#include "config.h"
#include "ext_target.h"
#include "ap_frames.h"
#include "keypad.h"
#include "keys.h"
#include "key_leds.h"
#include "dsky.h"
#include "recorder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static char g_buf[96];
static uint8_t g_n;

void conLine(const char *s) { Serial.println(s); }

static void cmdStatus() {
  char b[120];
  snprintf(b, sizeof b, "KCMk1 expansion v%s, up %lu s%s", KCM_EXP_VERSION, (unsigned long)(millis() / 1000),
           STANDALONE_TEST ? " (STANDALONE_TEST)" : "");
  conLine(b);
  snprintf(b, sizeof b, "  master: %s, %s; queue %u, acked %lu, frames %lu, RST restarts %u",
           extReleased() ? "released" : "boot hold", extMasterSilent() ? "SILENT" : "talking", extQueued(),
           (unsigned long)extCommandsAcked(), (unsigned long)extFramesReceived(), extRstRestarts());
  conLine(b);
  snprintf(b, sizeof b, "  keypad %s; key lights %.0f mA (cap scale %.2f), brightness %u %%",
           keypadPresent() ? "OK" : "MISSING", (double)ledsLastMa(), (double)ledsLastScale(), extBacklightPct());
  conLine(b);
  snprintf(b, sizeof b, "  touch %s, %lu taps; settings: key lights %u %%, panel %u %%, encoder %s, right side %s, tap rows %s",
           touchPresent() ? "OK" : "MISSING", (unsigned long)touchTaps(), settings().keyPct, settings().panelPct,
           settings().encReverse ? "reversed" : "normal", settings().instruments ? "instruments" : settings().showNow ? "now column" : "range only", settings().tapRows ? "on" : "off");
  conLine(b);
  const KspData &k = ksp();
  snprintf(b, sizeof b, "  KSP: %s%s, %lu attempts, %lu messages (%lu bad), last %lu ms ago%s%s",
           k.connected ? "connected" : "down", k.connected && k.flightScene ? ", flight" : "", (unsigned long)k.attempts,
           (unsigned long)k.rxCount, (unsigned long)k.rxBad, (unsigned long)(k.rxCount ? millis() - k.lastRxMs : 0),
           k.vesselName[0] ? ", vessel " : "", k.vesselName);
  conLine(b);
}

static void run(char *s) {
  char *cmd = strtok(s, " ");
  if (!cmd) return;
  if (!strcasecmp(cmd, "help")) { conLine("help | status | screen | key NAME [NAME ...] | tap X Y | flights | flight N summary|events|track|delete"); return; }
  if (!strcasecmp(cmd, "flights") || !strcasecmp(cmd, "flight")) {   // the recorder (0.8.0): restore the line strtok cut
    char line[96]; snprintf(line, sizeof line, "%s", cmd);
    for (char *t = strtok(nullptr, " "); t; t = strtok(nullptr, " ")) { strncat(line, " ", sizeof line - strlen(line) - 1); strncat(line, t, sizeof line - strlen(line) - 1); }
    recConsole(line, conLine);
    return;
  }
  if (!strcasecmp(cmd, "status")) { cmdStatus(); return; }
  if (!strcasecmp(cmd, "screen")) { dskyDump(conLine); return; }
  if (!strcasecmp(cmd, "tap")) {                       // a touch at display pixels, as the panel would report it
    char *xs = strtok(nullptr, " "), *ys = strtok(nullptr, " ");
    if (!xs || !ys) { conLine("tap X Y (pixels, 0-1023, 0-599)"); return; }
    menuTap((int16_t)atoi(xs), (int16_t)atoi(ys));
    return;
  }
  if (!strcasecmp(cmd, "key")) {
    for (char *t = strtok(nullptr, " "); t; t = strtok(nullptr, " ")) {
      uint8_t k = keyByName(t);
      if (k == K_NONE) { char b[48]; snprintf(b, sizeof b, "key: unknown %s", t); conLine(b); return; }
      keypadInject(k);
    }
    return;
  }
  conLine("unknown command (help)");
}

void consoleService() {
  while (Serial.available()) {
    int c = Serial.read();
    if (c == '\r' || c == '\n') { g_buf[g_n] = 0; if (g_n) run(g_buf); g_n = 0; }
    else if (g_n < sizeof g_buf - 1) g_buf[g_n++] = (char)c;
  }
}
