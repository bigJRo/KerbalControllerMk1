/***************************************************************************************
   I2CSlave.ino -- I2C slave interface for KCMk1 Annunciator
   Exposes Annunciator state to the KCMk1 master (Teensy 4.1) over I2C.

   Hardware (rev 2):
     I2C bus    : Wire2 (SCL2=24 / SDA2=25 on Teensy 4.1) — KCM_I2C_BUS
     Slave addr : 0x10
     INT pin    : INT_BUS = pin 0, OUTPUT, active-LOW (KCM_I2C_INT_PIN)
                  Annunciator asserts LOW when a fresh packet is ready.
                  Master reads via KCM_I2C_BUS.requestFrom(0x10, I2C_PACKET_SIZE).
                  Pin returns HIGH after the onRequest handler fires.
     RST pin    : pin 1, INPUT_PULLUP (KCM_I2C_RST_PIN), the master's shared reset line.
                  Open drain: the master pulls it low for 10 ms at its start-up and on
                  MSTR RESET. On a pulse (kdcRstPulseTaken(), KerbalDisplayCommon) the I2C
                  target is started again as setup() starts it, and the display state is
                  reset as for DISPLAY_RESET. No reboot: Simpit and the audio carry on.

   Outbound packet (Annunciator -> Master), I2C_PACKET_SIZE = 6 bytes:
     Byte 0  : 0xAC  -- sync/magic byte for framing validation
     Byte 1  : flags
                 bit 0 = simpitConnected
                 bit 1 = flightScene
                 bit 2 = masterAlarmOn
                 bits 3-7 reserved (0)
     Byte 2  : cautionWarningState bits  0-7
     Byte 3  : cautionWarningState bits  8-15
     Byte 4  : cautionWarningState bits 16-23
     Byte 5  : cautionWarningState bits 24-31 (only bit 24 = CW_EVA_ACTIVE used)
              -- all 25 C&W bits (CW_COUNT) are transmitted.

   Inbound packet (Master -> Annunciator):
     Byte 0  : controlByte
                 bits 7:4 = requestType
                   0x0 = NOP           -- no operation
                   0x1 = STATUS        -- request immediate status packet (asserts INT)
                   0x2 = PROCEED       -- proceed to main loop (release boot hold)
                   0x3 = MCU_RESET     -- soft reboot the Annunciator
                   0x4 = DISPLAY_RESET -- reset display state and redraw all screens
                 bit  3   = idle_state  (1 = switch to standby screen when not in flight)
                 bit  2   = audioOn     (1 = enable audio)
                 bit  1   = demoMode    (1 = enable demo mode)
                 bit  0   = debugMode   (1 = enable Serial debug output)
     Byte 1  : ctrlModeByte -- CtrlMode enum value (ctrl_Rover=0, ctrl_Plane=1, ctrl_Spacecraft=2)
     Byte 2  : ctrlGrpByte  -- active control group, 1-based (matches state.ctrlGrp)
     Legacy form is 3 bytes; the rev-2 extended form is 6 bytes (adds the bottom
     mode-grid flags + Cap readout); the rev-3 form is 9 bytes (adds relayed GPWS
     config). onI2CReceive accepts any of the three lengths, so the master can be
     upgraded independently. All forms are documented in
     Documents/Developer/I2C_Protocol_Specification.md §15.3.
       Byte 3  : modeFlags low  (MF_* bits 0-7)
       Byte 4  : modeFlags high (MF_* bits 8-11)
       Byte 5  : capValue       ("Cap" readout)
       Byte 6  : GPWS config     bits1:0=mode (0=OFF,1=ACTIVE,2=PROX),
                                 bit2=proxAlarm, bit3=rdvRadar
                                 (same layout the GPWS Input module reports)
       Byte 7  : GPWS threshold HIGH (int16 metres, big-endian -- altitude
                                 decision height, or target range in rdv mode)
       Byte 8  : GPWS threshold LOW
     The GPWS config originates on the GPWS Input Panel module (0x2A) and is passed
     through by the master; the Annunciator's GPWS function (GPWS.ino) consumes it.

   Expanding the protocol:
     Outbound: increment I2C_PACKET_SIZE, add fields to buildI2CPacket().
     Inbound:  define a new accepted length (as I2C_CMD_SIZE_GPWS = 9 did), grow
               I2C_CMD_SIZE_MAX / i2cCmdBuf, accept it in onI2CReceive(), and add
               the new fields to processI2CCommand().
     Update master sketch to match in both cases.
****************************************************************************************/
#include "KCMk1_Annunciator.h"

#define I2C_SLAVE_ADDR   KCM_I2C_ADDR_ANNUNCIATOR   // #3C from SystemConfig
#define I2C_INT_PIN      KCM_I2C_INT_PIN             // #3C from SystemConfig
#define I2C_PACKET_SIZE  6      // outbound: Annunciator -> Master (sync+flags+4 CW bytes = all 25 bits)
#define I2C_CMD_SIZE      3     // inbound (legacy): controlByte, ctrlMode, ctrlGrp
#define I2C_CMD_SIZE_EXT  6     // inbound (rev 2): + modeFlags(2) + capValue(1)
#define I2C_CMD_SIZE_GPWS 9     // inbound (rev 3): + GPWS config(1) + threshold(2)
#define I2C_CMD_SIZE_MAX  9     // largest accepted inbound command
#define I2C_SYNC_BYTE    KCM_I2C_SYNC_ANNUNCIATOR   // #3C from SystemConfig

// requestType values (bits 7:4 of controlByte)
#define I2C_REQ_NOP           0x0   // no operation
#define I2C_REQ_STATUS        0x1   // request immediate status packet
#define I2C_REQ_PROCEED       0x2   // proceed to main loop (release boot hold if waiting)
#define I2C_REQ_MCU_RESET     0x3   // soft reboot the Annunciator MCU
#define I2C_REQ_DISPLAY_RESET 0x4   // reset display state (redraw all screens)


/***************************************************************************************
   PACKET BUFFER
   Built by buildI2CPacket() and consumed by onI2CRequest().
   Declared volatile because it is written on the main thread and read
   from the Wire interrupt context.
****************************************************************************************/
static volatile uint8_t i2cPacket[I2C_PACKET_SIZE];
static volatile bool i2cPacketReady = false;

// Set to true when the master sends I2C_REQ_PROCEED. setup() spins on this
// flag after initialisation before clearing the screen and entering loop().
volatile bool i2cProceedReceived = false;


/***************************************************************************************
   PACKET FILL HELPER (#21)
   Writes current state into any I2C_PACKET_SIZE buffer. Used by both buildI2CPacket()
   and the change-detection path in updateI2CState() to avoid duplicated assembly.
   All 25 C&W bits are sent across 4 bytes (bytes 2-5).
****************************************************************************************/
static void fillI2CPacketBuffer(uint8_t *buf) {
  uint8_t flags = 0;
  if (simpitConnected)     flags |= (1 << 0);
  if (flightScene)         flags |= (1 << 1);
  if (state.masterAlarmOn) flags |= (1 << 2);
  buf[0] = I2C_SYNC_BYTE;
  buf[1] = flags;
  buf[2] = (uint8_t)(state.cautionWarningState & 0xFF);
  buf[3] = (uint8_t)((state.cautionWarningState >> 8)  & 0xFF);
  buf[4] = (uint8_t)((state.cautionWarningState >> 16) & 0xFF);
  buf[5] = (uint8_t)((state.cautionWarningState >> 24) & 0xFF);  // only bit 24 (EVA_ACTIVE) used
}

/***************************************************************************************
   BUILD PACKET
   Thin wrapper around fillI2CPacketBuffer() — writes into the live packet buffer.
****************************************************************************************/
static void buildI2CPacket() {
  fillI2CPacketBuffer((uint8_t *)i2cPacket);
}


/***************************************************************************************
   PROCESS I2C COMMAND
   Called from loop() to apply a received command packet.
   Runs on the main thread -- safe to modify state, globals, and call Serial.
****************************************************************************************/
static volatile uint8_t i2cCmdBuf[I2C_CMD_SIZE_MAX];  // volatile: written in ISR, read on main thread
static volatile uint8_t i2cCmdLen = 0;                 // bytes received for the pending command
static volatile bool i2cCmdReady = false;

// Takes a snapshot of the command (copied out of the ISR buffer under noInterrupts by
// updateI2CState), so a second write landing mid-way cannot tear the one being applied.
static void processI2CCommand(const uint8_t *cmd, uint8_t len) {
  uint8_t controlByte  = cmd[0];
  uint8_t ctrlModeByte = cmd[1];
  uint8_t ctrlGrpByte  = cmd[2];

  // --- Extended (rev 2) fields: bottom mode-grid flags + Cap readout ---
  // Present only when the master sends the 6-byte command; otherwise left as-is.
  if (len >= I2C_CMD_SIZE_EXT) {
    state.modeFlags = (uint16_t)cmd[3] | ((uint16_t)cmd[4] << 8);
    state.capValue  = cmd[5];
  }

  // --- GPWS (rev 3) fields: config byte + int16 altitude threshold ---
  // Relayed from the GPWS Input panel module. cfgByte bit layout matches the
  // module's reported state byte (bits1:0=mode, bit2=proxAlarm, bit3=rdvRadar);
  // threshold is big-endian metres. Applied only when the master sends 9+ bytes.
  if (len >= I2C_CMD_SIZE_GPWS) {
    uint8_t gpwsCfg  = cmd[6];
    int16_t gpwsThr  = (int16_t)(((uint16_t)cmd[7] << 8) | cmd[8]);
    gpwsSetConfig(gpwsCfg, gpwsThr);
  }

  // --- Lower nibble: mode configuration bits ---
  bool newDebug  = (controlByte >> 0) & 1;
  bool newDemo   = (controlByte >> 1) & 1;
  bool newAudio  = (controlByte >> 2) & 1;
  bool newIdle   = (controlByte >> 3) & 1;

  if (newDebug != debugMode) {
    debugMode = newDebug;
    setKDCDebugMode(debugMode);
    if (debugMode) Serial.println(F("Annunciator: I2C -- debugMode on"));
  }
  if (newAudio != audioEnabled) {
    audioEnabled = newAudio;
    if (!audioEnabled) audioSilence();
    if (debugMode) Serial.println(F("Annunciator: I2C -- audioEnabled updated"));
  }
  if (newDemo != demoMode) {
    demoMode = newDemo;
    if (demoMode) {
      // Switching into demo mode — reinitialise demo state so display animates
      // from sensible values rather than whatever Simpit last sent.
      initDemoMode();
      if (debugMode) Serial.println(F("Annunciator: I2C -- demoMode on, demo state reinitialised"));
    } else {
      // Back to live: onto the scene and vessel KSP has now (SimpitHandler.ino).
      leaveDemoMode();
      if (debugMode) Serial.println(F("Annunciator: I2C -- demoMode off, back to live"));
    }
  }
  if (newIdle != idleState) {
    idleState = newIdle;
    // If idle_state is now asserted and we are not in a flight scene,
    // switch to standby immediately.
    if (idleState && !flightScene && activeScreen != screen_Standby) {
      switchToScreen(screen_Standby);
    }
    if (debugMode) {
      Serial.print(F("Annunciator: I2C -- idleState="));
      Serial.println(idleState);
    }
  }

  // --- ctrlModeByte: update vehCtrlMode if valid ---
  if (ctrlModeByte <= ctrl_Spacecraft) {
    state.vehCtrlMode = (CtrlMode)ctrlModeByte;
  }

  // --- ctrlGrpByte: update active control group (1-based) ---
  if (ctrlGrpByte >= 1) {
    state.ctrlGrp = ctrlGrpByte;
  }

  // --- Upper nibble: requestType ---
  uint8_t reqType = (controlByte >> 4) & 0x0F;
  switch (reqType) {

    case I2C_REQ_NOP:
      break;

    case I2C_REQ_STATUS:
      // Force an immediate status packet -- assert INT so master can read us now.
      buildI2CPacket();
      i2cPacketReady = true;
      digitalWriteFast(I2C_INT_PIN, LOW);
      if (debugMode) Serial.println(F("Annunciator: I2C -- status requested"));
      break;

    case I2C_REQ_PROCEED:
      // Release the boot hold. setup() spins on i2cProceedReceived after
      // initialisation; setting it here allows setup() to continue.
      i2cProceedReceived = true;
      if (debugMode) Serial.println(F("Annunciator: I2C -- proceed"));
      break;

    case I2C_REQ_MCU_RESET:
      // Soft reboot via ARM AIRCR -- does not return.
      if (debugMode) {
        Serial.println(F("Annunciator: I2C -- MCU reset requested"));
        Serial.flush();
      }
      disconnectUSB();
      executeReboot();
      break;

    case I2C_REQ_DISPLAY_RESET:
      // Reset display state so all screens redraw from scratch on next loop pass.
      // The Annunciator calls resetDisplays() in addition to switchToScreen() because
      // it tracks per-flight boolean flags (inFlight, hasTarget, docked, etc.) that
      // must be cleared on a forced redraw. ResourceDisp and InfoDisp use
      // switchToScreen() only — they have no equivalent per-flight flags.
      if (debugMode) Serial.println(F("Annunciator: I2C -- display reset"));
      resetDisplays();
      switchToScreen(activeScreen);
      break;

    default:
      if (debugMode) {
        Serial.print(F("Annunciator: I2C -- unknown reqType 0x"));
        Serial.println(reqType, HEX);
      }
      break;
  }

  if (debugMode) {
    Serial.print(F("Annunciator: I2C cmd ctrl=0x"));
    Serial.print(controlByte, HEX);
    Serial.print(F(" mode="));
    Serial.print(ctrlModeByte);
    Serial.print(F(" grp="));
    Serial.println(ctrlGrpByte);
  }
}


/***************************************************************************************
   BUILD PACKET AND ASSERT INT
   Public helper called from setup() after initialisation is complete.
   Builds a fresh packet with current state and asserts the INT pin so the
   master knows a status update is ready to read.
****************************************************************************************/
void buildI2CPacketAndAssert() {
  buildI2CPacket();
  i2cPacketReady = true;
  digitalWriteFast(I2C_INT_PIN, LOW);
  if (debugMode) Serial.println(F("Annunciator: I2C -- init packet ready, asserting INT"));
}


/***************************************************************************************
   ON RECEIVE HANDLER
   Called by the Wire library when the master writes to us.
   Copies bytes into the command buffer -- processing deferred to loop().
   Must complete quickly -- runs in interrupt context.
****************************************************************************************/
// BACKLIGHT frame (master -> panel, I2C spec §15.3): [0xB8, flight %, standby %, 0].
// Latched in the receive ISR, applied by updateI2CState() on the main thread.
static volatile uint8_t blFlight = 0, blStandby = 0;
static volatile bool    blReady  = false;
static inline void blLatch(const uint8_t *b) { blFlight = b[1]; blStandby = b[2]; blReady = true; }
static inline void blApply() {
  noInterrupts();
  bool r = blReady; uint8_t f = blFlight, s = blStandby; blReady = false;
  interrupts();
  if (r) kcmBacklightSetLevels(f, s);
}

static void onI2CReceive(int numBytes) {
  // Accept the legacy 3-byte command, the rev-2 6-byte extended command, or the
  // rev-3 9-byte command (adds relayed GPWS config).
  if (numBytes == I2C_CMD_SIZE || numBytes == I2C_CMD_SIZE_EXT ||
      numBytes == I2C_CMD_SIZE_GPWS) {
    for (int i = 0; i < numBytes; i++) {
      i2cCmdBuf[i] = KCM_I2C_BUS.read();
    }
    i2cCmdLen   = (uint8_t)numBytes;
    i2cCmdReady = true;
  } else if (numBytes == KCM_I2C_BACKLIGHT_LEN) {
    uint8_t b[KCM_I2C_BACKLIGHT_LEN];
    for (int i = 0; i < numBytes; i++) b[i] = KCM_I2C_BUS.read();
    if (b[0] == KCM_I2C_SYNC_BACKLIGHT) blLatch(b);
  } else {
    // Drain unexpected bytes
    while (KCM_I2C_BUS.available()) KCM_I2C_BUS.read();
  }
}


/***************************************************************************************
   ON REQUEST HANDLER
   Called by the Wire library when the master issues a requestFrom(0x10, N).
   Writes the packet and deasserts the interrupt pin.
   Must complete quickly -- runs in interrupt context.
****************************************************************************************/
static void onI2CRequest() {
  KCM_I2C_BUS.write((uint8_t *)i2cPacket, I2C_PACKET_SIZE);
  digitalWriteFast(I2C_INT_PIN, HIGH);   // deassert interrupt
  i2cPacketReady = false;
}


/***************************************************************************************
   SETUP I2C SLAVE
   Call from setup() after Wire is ready. i2cSlaveStart() is also the restart on an RST
   pulse from the master: INT released, the target (re)started, a fresh packet.
****************************************************************************************/
static void i2cSlaveStart() {
  pinMode(I2C_INT_PIN, OUTPUT);
  digitalWriteFast(I2C_INT_PIN, HIGH);   // idle high

  KCM_I2C_BUS.begin(I2C_SLAVE_ADDR);
  KCM_I2C_BUS.onRequest(onI2CRequest);
  KCM_I2C_BUS.onReceive(onI2CReceive);

  buildI2CPacket();
  i2cPacketReady = false;
}

void setupI2CSlave() {
  kdcBoardInputsBegin();                 // RST (pin 1) and AUDIO_BUSY (pin 11): INPUT_PULLUP
  i2cSlaveStart();

  if (debugMode) Serial.println(F("Annunciator: I2C slave ready at 0x10"));
}


/***************************************************************************************
   RST PULSE FROM THE MASTER
   The master pulses RST at its start-up and on MSTR RESET (Preorder_Review 7.3.2). The
   I2C target is started again; past the boot hold the display state is reset as for
   DISPLAY_RESET; in the boot hold the packet is offered again with INT asserted, as
   setup() left it. The master's own DISPLAY_RESET command usually follows on MSTR RESET.
****************************************************************************************/
uint16_t i2cRstRestarts = 0;   // RST pulses acted on since power-up (debug output, host test)

static void onRstPulse() {
  i2cRstRestarts++;
  if (debugMode) {
    Serial.print(F("Annunciator: RST pulse "));
    Serial.print(i2cRstRestarts);
    Serial.println(F(" -- I2C slave restarted, display reset"));
  }
  i2cSlaveStart();
  if (!i2cProceedReceived) { buildI2CPacketAndAssert(); return; }
  resetDisplays();
  switchToScreen(activeScreen);
}


/***************************************************************************************
   UPDATE I2C STATE
   Call from loop(). Two responsibilities:
   1. Apply any pending inbound command from the master (deferred from interrupt).
   2. Detect outbound state changes and assert INT when a fresh packet is ready.
   Change detection builds a fresh candidate packet and compares it byte-by-byte
   against the last transmitted packet, keeping all assembly logic in one place.
****************************************************************************************/
void updateI2CState() {
  // --- Apply any pending inbound command (snapshot it out of the ISR buffer) ---
  uint8_t cmd[I2C_CMD_SIZE_MAX];
  uint8_t len = 0;
  noInterrupts();
  if (i2cCmdReady) {
    len = i2cCmdLen;
    for (uint8_t i = 0; i < len; i++) cmd[i] = i2cCmdBuf[i];
    i2cCmdReady = false;
  }
  interrupts();
  if (len) processI2CCommand(cmd, len);
  blApply();
  if (kdcRstPulseTaken()) onRstPulse();

  // --- Detect outbound state changes (#21) ---
  if (!i2cPacketReady) {
    uint8_t candidate[I2C_PACKET_SIZE];
    fillI2CPacketBuffer(candidate);
    if (memcmp((uint8_t *)i2cPacket, candidate, I2C_PACKET_SIZE) != 0) {
      // Guard the copy against onI2CRequest() firing mid-memcpy (torn packet).
      noInterrupts();
      memcpy((uint8_t *)i2cPacket, candidate, I2C_PACKET_SIZE);
      i2cPacketReady = true;
      interrupts();
      digitalWriteFast(I2C_INT_PIN, LOW);
      if (debugMode) Serial.println(F("Annunciator: I2C packet ready"));
    }
  }
}
