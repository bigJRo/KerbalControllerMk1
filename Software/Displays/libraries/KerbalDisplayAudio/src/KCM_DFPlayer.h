#ifndef KCM_DFPLAYER_H
#define KCM_DFPLAYER_H

/***************************************************************************************
   KCM_DFPlayer — minimal, dependency-free DFPlayer Mini driver for the
   Kerbal Controller Mk1 7" TFT Display Driver board (KC-01-1911).

   The DFPlayer Mini (plugged into sockets P5 / P6) plays numbered .mp3/.wav
   clips from its own microSD card for sampled audio (voice callouts, ambience,
   alert stingers) that the tone() amp path in KerbalDisplayAudio can't
   synthesise. It is fire-and-forget over a 9600-baud UART:

       Teensy Serial2 TX2 (pin 8 / AUDIO_TX) -> DFPlayer RX
       Teensy Serial2 RX2 (pin 7 / AUDIO_RX) <- DFPlayer TX

   On the carrier board the DFPlayer BUSY line drives a front-panel status LED via
   Q1 and (KC-01-1911 V2.1) is also wired back to the Teensy on AUDIO_BUSY / pin 11
   (KCM_AUDIO_BUSY_PIN). BUSY is LOW while a clip is playing and HIGH when idle, so
   attachBusyPin() + isPlaying() let a sketch tell when playback has finished. If the
   busy pin is not attached, commands are simply sent open-loop. This driver
   implements the DFPlayer 10-byte command frame directly, so no third-party
   DFPlayer library is required.

   Frame: 7E FF 06 CMD FB PARAM_H PARAM_L CK_H CK_L EF
          checksum = -(sum of bytes FF..PARAM_L)

   Usage:
     #include <KCM_DFPlayer.h>
     KCM_DFPlayer dfp(KCM_DFPLAYER_SERIAL);   // Serial2
     void setup() {
       dfp.begin();
       dfp.setVolume(6);                     // at most KCM_DFP_VOLUME_MAX (8)
       dfp.attachBusyPin(KCM_AUDIO_BUSY_PIN); // pin 11 — optional, enables isPlaying()
     }
     dfp.playTrack(1);            // play 0001.mp3 in the root / first index
     dfp.playFolderTrack(2, 5);   // play /02/005.mp3
     if (!dfp.isPlaying()) { ... } // true while a clip is playing (BUSY low)

   Licensed under the GNU General Public License v3.0 (GPL-3.0).
   Written for Jeb's Controller Works.
****************************************************************************************/

#include <Arduino.h>

/***************************************************************************************
   VOLUME CAP (Preorder_Review 7.3.1, Power_Budget v1.4 §4)
   The DFPlayer runs from the 7" driver's 3.3 V AP2112K (600 mA), itself fed from 5 V,
   and its 3.3 V is close to the DFPlayer's 3.2 V minimum, so a loud clip can sag the
   rail and reset the DFPlayer mid-clip. setVolume() never sets more than this.

   Arithmetic (estimates, recalled, until the bench measurement in Power_Budget §4):
     DFPlayer at volume 30 into the 4 ohm speaker: about 450 mA at 3.3 V; idle about
     20 mA. The supply current of its class-AB amplifier follows the output amplitude.
     Taking the volume steps as linear in amplitude (the worst case: a dB-stepped taper
     draws less at the same step),
       I(v) = 20 + (450 - 20) x v / 30 mA
       I(8) = 20 + 430 x 8 / 30 = 135 mA
     AP2112K: 3.3 V logic 120 mA + 135 = 255 mA (43 % of 600 mA), dissipating
     (5.0 - 3.3) V x 0.255 A = 0.43 W (at volume 30: 570 mA, about 1.0 W).
     The Annunciator's 5 V: 760 (driver) + 140 (PAM8302A, capped by its R10 trim)
     + 135 = 1,035 mA, on its 1.2 A MPM3610 (at volume 30: about 1.76 A).
     Output: amplitude 8/30, so about 7 % of full power (-11.5 dB), roughly 0.2 W
     into the 3 W speaker: a clear callout at desk distance.
   Raise it only after measuring the 3.3 V rail with a clip playing (Hardware
   Reference §15 item 17). The tone path (PAM8302A) has no firmware level: tone() is
   a logic-level square wave, and its loudness is the R10 trim.
****************************************************************************************/
#ifndef KCM_DFP_VOLUME_MAX
#define KCM_DFP_VOLUME_MAX 8
#endif

class KCM_DFPlayer {
 public:
  explicit KCM_DFPlayer(HardwareSerial &port) : _port(port) {}

  // Open the UART and apply an initial volume (0..KCM_DFP_VOLUME_MAX). Allow ~1s
  // after power-on for the DFPlayer to boot before the first play command.
  void begin(uint8_t volume = KCM_DFP_VOLUME_MAX, uint32_t baud = 9600);

  void setVolume(uint8_t volume);      // 0..30, clamped to KCM_DFP_VOLUME_MAX
  void playTrack(uint16_t track);      // global index (0x03)
  void playFolderTrack(uint8_t folder, uint8_t track);  // /FF/TTT (0x0F)
  void loopTrack(uint16_t track);      // 0x08
  void stop();                         // 0x16
  void pause();                        // 0x0E
  void resume();                       // 0x0D
  void reset();                        // 0x0C

  // Optional hardware BUSY line (DFPlayer BUSY -> AUDIO_BUSY, KCM_AUDIO_BUSY_PIN).
  // BUSY is LOW while a clip plays, HIGH when idle; read as INPUT_PULLUP.
  void attachBusyPin(uint8_t pin);
  bool busyPinAttached() const { return _busyPin != NO_PIN; }
  // True while a clip is playing (BUSY asserted low). Returns false when no busy
  // pin is attached, so guard on busyPinAttached() if that distinction matters.
  bool isPlaying() const;

 private:
  static const uint8_t NO_PIN = 0xFF;
  void sendCmd(uint8_t cmd, uint16_t param);
  HardwareSerial &_port;
  uint8_t _busyPin = NO_PIN;
};

#endif // KCM_DFPLAYER_H
