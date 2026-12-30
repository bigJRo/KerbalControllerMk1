/***************************************************************************************
   ext_target.cpp — the expansion's side of EXT (I2C spec §15.5).

   The master reads 14 bytes: [0xA4, flags, program, queued, cmdSeq, cmdOp, float32 LE,
   xsum (XOR of bytes 4–9), fw major, minor, patch]. Bytes 4–10 are Information Display
   2's command frame: the head of a 16-slot queue (15 usable), exposed until the master
   ACKs its sequence number in a CONTROL write. EXT_INT_1 (pin 0) is low while the queue
   is not empty.

   Writes from the master land by length and sync byte: 2 bytes is CONTROL
   [controlByte, ackSeq]; 4 bytes with 0xB8 is BACKLIGHT; 0xA5–0xA9 and 0xAA are the
   status frames, each in its own slot, because the master sends the summary and a full
   frame back to back; 21 bytes with 0xA3 is the panel-state frame for the checklists
   (0.7.0). The ISR only copies; the main thread applies (extTargetService),
   taking each slot under noInterrupts so nothing is read half old, half new.

   The status packet is built on the main thread and copied into the live buffer under
   noInterrupts, so the ISR never sends a torn packet.
****************************************************************************************/
#include "ext_target.h"
#include "config.h"
#include "ap_frames.h"
#include "checklist.h"
#include "specs.h"
#include "seq_list.h"
#include <Wire.h>
#include <string.h>

#define EXT_BUS Wire2

struct Slot { volatile uint8_t b[EXT_PUSH_MAX]; volatile uint8_t n; volatile bool ready; };

static volatile uint8_t g_packet[EXP_STATUS_LEN];
static volatile uint8_t g_ctl[2];
static volatile bool    g_ctlReady;
static volatile uint8_t g_bl[BACKLIGHT_LEN];
static volatile bool    g_blReady;
static Slot             g_frames[6];          // 0xA5 … 0xAA
static Slot             g_panelSlot;          // 0xA3, the panel-state frame (0.7.0)
static Slot             g_verSlot;            // 0xB5, the versions (0.11.0, master 0.19.0; V91)
static Slot             g_seqSlot;            // 0xA0, the sequencer (0.19.0, master 0.26.0)
static Slot             g_tlSlot;             // 0xA2, TOGA and LAND (0.17.0, master 0.24.0)
static Slot             g_winSlot;            // 0xA1, the launch window (0.16.0, master 0.23.0)
static Slot             g_optSlot;            // 0xB6, DAP, POINTING, FINISH (0.13.0, master 0.20.0)
static volatile uint32_t g_ctlCount;          // CONTROL writes seen (ISR)

static bool       g_released;
static ExtControl g_control;
static uint32_t   g_lastCtlMs;
static bool       g_everCtl;
static uint8_t    g_blPct = LED_DEFAULT_PCT, g_blStandbyPct = PANEL_STANDBY_DEFAULT_PCT;
static uint32_t   g_framesRx, g_acked;
static uint16_t   g_rstRestarts;

struct Cmd { uint8_t seq, op; float v; };
static Cmd     g_q[CMD_QUEUE_SLOTS];
static uint8_t g_qHead, g_qTail, g_nextSeq = 1;
static uint8_t g_flags, g_program = 0xFF;

static uint8_t qCount() { return (uint8_t)((g_qTail + CMD_QUEUE_SLOTS - g_qHead) % CMD_QUEUE_SLOTS); }

static void publish() {
  uint8_t p[EXP_STATUS_LEN] = { SYNC_EXPANSION, g_flags, g_program, qCount() };
  if (g_released) p[1] |= 0x08;
  if (qCount()) {
    const Cmd &c = g_q[g_qHead];
    p[4] = c.seq; p[5] = c.op; memcpy(p + 6, &c.v, 4);
  }
  for (uint8_t i = 4; i < 10; i++) p[10] ^= p[i];
  p[11] = KCM_EXP_VERSION_MAJOR; p[12] = KCM_EXP_VERSION_MINOR; p[13] = KCM_EXP_VERSION_PATCH;
  noInterrupts();
  memcpy((uint8_t *)g_packet, p, EXP_STATUS_LEN);
  interrupts();
  digitalWriteFast(PIN_EXT_INT_1, qCount() ? LOW : HIGH);
}

/*-------------------------------------------------------------------------------------
  ISR side
-------------------------------------------------------------------------------------*/
static void onReceive(int n) {
  uint8_t tmp[EXT_PUSH_MAX];
  int k = 0;
  while (EXT_BUS.available() && k < EXT_PUSH_MAX) tmp[k++] = (uint8_t)EXT_BUS.read();
  while (EXT_BUS.available()) EXT_BUS.read();
  if (k != n) return;                          // longer than the buffer: dropped
  if (n == 2) {
    g_ctl[0] = tmp[0]; g_ctl[1] = tmp[1]; g_ctlReady = true; g_ctlCount++;
  } else if (n == BACKLIGHT_LEN && tmp[0] == SYNC_BACKLIGHT) {
    for (int i = 0; i < n; i++) g_bl[i] = tmp[i];
    g_blReady = true;
  } else if (n == LEN_PANEL_STATE && tmp[0] == SYNC_PANEL_STATE) {
    for (int i = 0; i < n; i++) g_panelSlot.b[i] = tmp[i];
    g_panelSlot.n = (uint8_t)n; g_panelSlot.ready = true;
  } else if (n == LEN_VERSIONS && tmp[0] == SYNC_VERSIONS) {
    for (int i = 0; i < n; i++) g_verSlot.b[i] = tmp[i];
    g_verSlot.n = (uint8_t)n; g_verSlot.ready = true;
  } else if (n == LEN_SEQ && tmp[0] == SYNC_SEQ) {
    for (int i = 0; i < n; i++) g_seqSlot.b[i] = tmp[i];
    g_seqSlot.n = (uint8_t)n; g_seqSlot.ready = true;
  } else if (n == LEN_P82 && tmp[0] == SYNC_P82) {
    for (int i = 0; i < n; i++) g_tlSlot.b[i] = tmp[i];
    g_tlSlot.n = (uint8_t)n; g_tlSlot.ready = true;
  } else if (n == LEN_WINDOW && tmp[0] == SYNC_WINDOW) {
    for (int i = 0; i < n; i++) g_winSlot.b[i] = tmp[i];
    g_winSlot.n = (uint8_t)n; g_winSlot.ready = true;
  } else if (n == LEN_OPTIONS && tmp[0] == SYNC_OPTIONS) {
    for (int i = 0; i < n; i++) g_optSlot.b[i] = tmp[i];
    g_optSlot.n = (uint8_t)n; g_optSlot.ready = true;
  } else if (n >= 3 && tmp[0] >= SYNC_ASCENT && tmp[0] <= SYNC_SUMMARY) {
    Slot &s = g_frames[tmp[0] - SYNC_ASCENT];
    for (int i = 0; i < n; i++) s.b[i] = tmp[i];
    s.n = (uint8_t)n; s.ready = true;
  }
}

static void onRequest() {
  EXT_BUS.write((const uint8_t *)g_packet, EXP_STATUS_LEN);
}

/*-------------------------------------------------------------------------------------
  Main thread
-------------------------------------------------------------------------------------*/
void extTargetBegin() {
  pinMode(PIN_EXT_INT_1, OUTPUT);
  digitalWriteFast(PIN_EXT_INT_1, HIGH);
  noInterrupts();
  g_ctlReady = g_blReady = false;
  for (auto &s : g_frames) s.ready = false;
  g_panelSlot.ready = false;
  g_verSlot.ready = false;
  g_optSlot.ready = false;
  g_winSlot.ready = false;
  g_tlSlot.ready = false;
  g_seqSlot.ready = false;
  interrupts();
  EXT_BUS.begin(ADDR_EXPANSION);
  EXT_BUS.onReceive(onReceive);
  EXT_BUS.onRequest(onRequest);
  publish();
}

static void applyControl(const uint8_t *c) {
  g_control.requestType = c[0] >> 4;
  g_control.debug = c[0] & 0x01;
  g_control.demo  = c[0] & 0x02;
  g_control.idle  = c[0] & 0x08;
  if (g_control.requestType == REQ_PROCEED) g_released = true;
  g_lastCtlMs = millis();
  g_everCtl = true;
  uint8_t ack = c[1];
  if (ack && qCount() && g_q[g_qHead].seq == ack) {
    g_qHead = (uint8_t)((g_qHead + 1) % CMD_QUEUE_SLOTS);
    g_acked++;
  }
}

void extTargetService() {
  // RST: a low pulse from the master restarts the target (no reboot), as on the displays.
  static uint32_t lowSince = 0; static bool lowSeen = false, acted = false;
  if (digitalReadFast(PIN_RST) == LOW) {
    if (!lowSeen) { lowSeen = true; lowSince = millis(); acted = false; }
    if (!acted && millis() - lowSince >= RST_MIN_LOW_MS) { acted = true; g_rstRestarts++; extTargetBegin(); }
  } else {
    lowSeen = false;
  }

  uint8_t c[2]; bool haveCtl;
  noInterrupts();
  haveCtl = g_ctlReady;
  if (haveCtl) { c[0] = g_ctl[0]; c[1] = g_ctl[1]; g_ctlReady = false; }
  interrupts();
  if (haveCtl) applyControl(c);

  uint8_t bl[BACKLIGHT_LEN]; bool haveBl;
  noInterrupts();
  haveBl = g_blReady;
  if (haveBl) { for (int i = 0; i < BACKLIGHT_LEN; i++) bl[i] = g_bl[i]; g_blReady = false; }
  interrupts();
  if (haveBl) { g_blPct = bl[1] > 100 ? 100 : bl[1]; g_blStandbyPct = bl[2] > 100 ? 100 : bl[2]; }

  for (auto &s : g_frames) {
    uint8_t b[EXT_PUSH_MAX], n = 0; bool r;
    noInterrupts();
    r = s.ready;
    if (r) { n = s.n; for (int i = 0; i < n; i++) b[i] = s.b[i]; s.ready = false; }
    interrupts();
    if (r && apfIngest(b, n)) g_framesRx++;
  }
  {
    uint8_t b[EXT_PUSH_MAX], n = 0; bool r;
    noInterrupts();
    r = g_panelSlot.ready;
    if (r) { n = g_panelSlot.n; for (int i = 0; i < n; i++) b[i] = g_panelSlot.b[i]; g_panelSlot.ready = false; }
    interrupts();
    if (r && clIngestPanel(b, n)) g_framesRx++;
  }
  {
    uint8_t b[EXT_PUSH_MAX], n = 0; bool r;
    noInterrupts();
    r = g_verSlot.ready;
    if (r) { n = g_verSlot.n; for (int i = 0; i < n; i++) b[i] = g_verSlot.b[i]; g_verSlot.ready = false; }
    interrupts();
    if (r && spIngestVersions(b, n)) g_framesRx++;
  }
  {
    uint8_t b[EXT_PUSH_MAX], n = 0; bool r;
    noInterrupts();
    r = g_optSlot.ready;
    if (r) { n = g_optSlot.n; for (int i = 0; i < n; i++) b[i] = g_optSlot.b[i]; g_optSlot.ready = false; }
    interrupts();
    if (r && apfIngestOptions(b, n)) g_framesRx++;
  }
  {
    uint8_t b[EXT_PUSH_MAX], n = 0; bool r;
    noInterrupts();
    r = g_winSlot.ready;
    if (r) { n = g_winSlot.n; for (int i = 0; i < n; i++) b[i] = g_winSlot.b[i]; g_winSlot.ready = false; }
    interrupts();
    if (r && apfIngestWindow(b, n)) g_framesRx++;
  }
  {
    uint8_t b[EXT_PUSH_MAX], n = 0; bool r;
    noInterrupts();
    r = g_tlSlot.ready;
    if (r) { n = g_tlSlot.n; for (int i = 0; i < n; i++) b[i] = g_tlSlot.b[i]; g_tlSlot.ready = false; }
    interrupts();
    if (r && apfIngestTl(b, n)) g_framesRx++;
  }
  {
    uint8_t b[EXT_PUSH_MAX], n = 0; bool r;
    noInterrupts();
    r = g_seqSlot.ready;
    if (r) { n = g_seqSlot.n; for (int i = 0; i < n; i++) b[i] = g_seqSlot.b[i]; g_seqSlot.ready = false; }
    interrupts();
    if (r && seqIngestFrame(b, n)) g_framesRx++;
  }
  publish();
}

bool extQueueCommand(uint8_t op, float v) {
  if (qCount() >= CMD_QUEUE_SLOTS - 1) return false;
  g_q[g_qTail] = { g_nextSeq, op, v };
  g_nextSeq = g_nextSeq == 255 ? 1 : g_nextSeq + 1;
  g_qTail = (uint8_t)((g_qTail + 1) % CMD_QUEUE_SLOTS);
  publish();
  return true;
}

void extSetStatus(uint8_t flags, uint8_t program) { g_flags = flags & 0x07; g_program = program; }
bool extReleased() { return g_released; }
bool extMasterSilent() { return !g_everCtl || millis() - g_lastCtlMs >= MASTER_SILENT_MS; }
const ExtControl &extControl() { return g_control; }
uint8_t  extBacklightPct() { return g_blPct; }
uint8_t  extBacklightStandbyPct() { return g_blStandbyPct; }
uint8_t  extQueued() { return qCount(); }
uint32_t extFramesReceived() { return g_framesRx; }
uint32_t extCommandsAcked() { return g_acked; }
uint16_t extRstRestarts() { return g_rstRestarts; }
