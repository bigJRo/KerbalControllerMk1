static void name(const char *s) { feed(VESSEL_NAME_MESSAGE, s, (byte)strlen(s)); }
static void ctl(uint8_t cb) { uint8_t c[2] = { cb, 0 }; processI2CCommand(c); }
static bool layoutIs(const ResourceType *t, uint8_t n) {
  if (slotCount != n) return false;
  for (uint8_t i = 0; i < n; i++) {        // same set of bars (Main sorts them)
    bool found = false;
    for (uint8_t j = 0; j < slotCount; j++) if (slots[j].type == t[i]) found = true;
    if (!found) return false;
  }
  return true;
}
static void blStandby_() { scene(1); }
static void blFlight_() { scene(0); }
int main(int, char **) {
  simpitConnected = true;
  scene(0); frames(2);
  name("Kerbal X"); frames(2);
  static const ResourceType mine[] = { RES_LIQUID_FUEL, RES_LIQUID_OX, RES_ELEC_CHARGE };
  slotCount = 0;
  for (ResourceType t : mine) { slots[slotCount] = ResourceSlot(); slots[slotCount].type = t; slotCount++; }
  saveVesselSlots(currentVesselName); frames(2);
  CHECK(layoutIs(mine, 3) && flightScene, "live: the vessel's own 3-bar layout, in flight");
  ctl(0x20 | 0x02); frames(5);                          // PROCEED + demo
  CHECK(demoMode && !layoutIs(mine, 3), "demo: demo's bars");
  scene(1); frames(3);
  CHECK(demoMode && !flightScene && activeScreen == screen_Main, "demo: leaving flight tracked, screen kept");
  name("Kerbal X"); frames(2);
  CHECK(!layoutIs(mine, 3), "demo: telemetry ignored");
  scene(0); frames(2);
  CHECK(demoMode && flightScene, "demo: re-entering flight tracked");
  ctl(0x20); frames(2);                                 // demo off
  CHECK(!demoMode && activeScreen == screen_Main, "demo off in flight: Main");
  name("Kerbal X"); frames(2);
  CHECK(layoutIs(mine, 3), "demo off: the vessel's own layout recalled, not demo's");
  ctl(0x20 | 0x02); frames(3); scene(1); frames(2); ctl(0x20); frames(2);
  CHECK(!demoMode && !flightScene && activeScreen == screen_Standby, "demo off out of flight: Standby");
  // Status byte 4, the matching preset (3.18.0); none with RESOURCE_DISP_EXPANSION 0 (3.19.0)
  scene(0); frames(2);
#if RESOURCE_DISP_EXPANSION
  uint8_t pk[I2C_PACKET_SIZE];
  CHECK(I2C_PACKET_SIZE == 5, "status packet: 5 bytes");
  slotCount = 0;
  for (ResourceType t : mine) { slots[slotCount] = ResourceSlot(); slots[slotCount].type = t; slotCount++; }
  fillI2CPacketBuffer(pk);
  CHECK(pk[4] == 0, "preset: a custom set is 0");
  for (uint8_t i = 0; i < RES_COUNT; i++) resPresence[i] = PRES_PRESENT;
  loadPreset(3); fillI2CPacketBuffer(pk);
  CHECK(pk[4] == 4, "preset: ACFT loaded reads 4");
  ResourceSlot keep = slots[0]; slots[0] = slots[slotCount - 1]; slots[slotCount - 1] = keep; slots[0].bug = 40;
  fillI2CPacketBuffer(pk);
  CHECK(pk[4] == 4, "preset: order and reserve bugs do not count");
  slotCount--; fillI2CPacketBuffer(pk);
  CHECK(pk[4] == 0, "preset: a resource taken out, aboard: 0");
  resPresence[RES_SOLID_FUEL] = PRES_ABSENT; resPresence[RES_ABLATOR] = PRES_ABSENT;
  loadPreset(0); fillI2CPacketBuffer(pk);
  CHECK(slotCount == 7 && pk[4] == 1, "preset: SPC on a vessel without SF and ablator (skipped at load) still reads 1");
  evaActive = true; fillI2CPacketBuffer(pk);
  CHECK(pk[4] == 0, "preset: 0 on EVA");
  evaActive = false;
  for (uint8_t i = 0; i < RES_COUNT; i++) resPresence[i] = PRES_UNKNOWN;
#else
  CHECK(I2C_PACKET_SIZE == 4, "status packet: 4 bytes, no preset (RESOURCE_DISP_EXPANSION 0)");
#endif
  backlightChecks(blStandby_, blFlight_);
  rstChecks();
  return stDone();
}
