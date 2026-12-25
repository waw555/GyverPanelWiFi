constexpr uint16_t EFFECT_SYNC_ADDR = 328;
constexpr uint16_t EFFECT_SYNC_PORT = 39772;
constexpr size_t EFFECT_SYNC_HEADER = 16;
constexpr uint8_t EFFECT_SYNC_SNAPSHOT = 1, EFFECT_SYNC_ACK = 2;

static WiFiUDP effectSyncRx, effectSyncTx;
static bool effectSyncListening, effectSyncRequested, effectSyncPending;
static uint8_t effectSyncPacket[EFFECT_SYNC_HEADER + (MAX_EFFECT + 1 - USE_SD) * 5];
static uint8_t effectSyncIncoming[sizeof(effectSyncPacket)];
static uint32_t effectSyncSession, effectSyncRevision, effectSyncHash, effectSyncCheckAt;
static uint32_t effectSyncSentAt, effectSyncSnapshotAt, effectSyncReceivedSession, effectSyncReceivedRevision;
static uint8_t effectSyncConfirmed;

static IPAddress effectSyncReadAddress(uint16_t address) {
  return IPAddress(EEPROMread(address), EEPROMread(address + 1), EEPROMread(address + 2), EEPROMread(address + 3));
}

IPAddress effectSyncSource() {
  const IPAddress saved = effectSyncReadAddress(EFFECT_SYNC_ADDR + 1);
  if (saved != IPAddress(0, 0, 0, 0)) return saved;
  return wallIsFollower(panelWallRole()) ? panelWallPeer() : IPAddress(0, 0, 0, 0);
}

IPAddress effectSyncTarget(uint8_t index) {
  if (index >= EFFECT_SYNC_PEERS) return IPAddress(0, 0, 0, 0);
  const IPAddress saved = effectSyncReadAddress(EFFECT_SYNC_ADDR + 5 + index * 4);
  if (index != 0 || saved != IPAddress(0, 0, 0, 0)) return saved;
  return wallIsLeader(panelWallRole()) ? panelWallPeer() : IPAddress(0, 0, 0, 0);
}

bool effectSyncAutomatic() { return EEPROMread(EFFECT_SYNC_ADDR) == 1; }
bool effectSyncWaiting() { return effectSyncRequested || effectSyncPending; }

bool effectSyncTargetConfirmed(uint8_t index) {
  return index < EFFECT_SYNC_PEERS && (effectSyncConfirmed & (1 << index));
}

void configureEffectSync(bool automatic, const IPAddress &source, const IPAddress *peers) {
  EEPROMwrite(EFFECT_SYNC_ADDR, automatic ? 1 : 0);
  for (uint8_t octet = 0; octet < 4; ++octet) {
    EEPROMwrite(EFFECT_SYNC_ADDR + 1 + octet, source[octet]);
    for (uint8_t index = 0; index < EFFECT_SYNC_PEERS; ++index) {
      EEPROMwrite(EFFECT_SYNC_ADDR + 5 + index * 4 + octet, peers[index][octet]);
    }
  }
}

void requestEffectSync() {
  effectSyncRequested = true;
  effectSyncConfirmed = 0;
}

static uint8_t effectSyncTargetMask() {
  uint8_t mask = 0;
  for (uint8_t index = 0; index < EFFECT_SYNC_PEERS; ++index) {
    if (effectSyncTarget(index) != IPAddress(0, 0, 0, 0)) mask |= 1 << index;
  }
  return mask;
}

static uint32_t effectSyncDigest() {
  uint32_t hash = 2166136261UL;
  for (uint8_t effect = 0; effect < MAX_EFFECT; ++effect) {
    const uint16_t address = effectSettingsAddress(effect);
    for (uint8_t field = 0; field < 5; ++field) hash = (hash ^ EEPROMread(address + field)) * 16777619UL;
  }
  hash = (hash ^ cardiogramPauseSeconds(CARDIOGRAM_PAUSE_ADDR)) * 16777619UL;
  return (hash ^ (EEPROMread(WALL_EFFECTS_ADDR) & 63)) * 16777619UL;
}

static void effectSyncSend(const IPAddress &target, const uint8_t *bytes, size_t count) {
  if (!effectSyncTx.beginPacket(target, EFFECT_SYNC_PORT)) return;
  effectSyncTx.write(bytes, count);
  effectSyncTx.endPacket();
}

static bool applyEffectSnapshot(const uint8_t *packet, size_t size) {
  const uint8_t hasSD = packet[5], count = packet[6];
  if (hasSD > 1 || count != MAX_EFFECT + hasSD - USE_SD ||
      size != EFFECT_SYNC_HEADER + size_t(count) * 5 || packet[7] > 30 || packet[12] > 63) return false;
  for (uint8_t id = 0; id < count; ++id) {
    const uint8_t *entry = packet + EFFECT_SYNC_HEADER + size_t(id) * 5;
    if (entry[4] < 10) return false;
  }
  bool activeChanged = false;
  for (uint8_t id = 0; id < count; ++id) {
    if (hasSD && !USE_SD && id == 62) continue;
    const uint8_t effect = id >= 62 ? id + USE_SD - hasSD : id;
    const uint16_t address = effectSettingsAddress(effect);
    const uint8_t *entry = packet + EFFECT_SYNC_HEADER + size_t(id) * 5;
    if (effect == MC_FIREWORKS_VOLLEY && !(entry[1] & FIREWORKS_SLOT_MARKER)) continue;
    for (uint8_t field = 0; field < 5; ++field) {
      if (EEPROMread(address + field) == entry[field]) continue;
      EEPROMwrite(address + field, entry[field]);
      activeChanged |= thisMode == effect;
    }
    getEffectSpeed(effect);
    getScaleForEffect(effect);
    getScaleForEffect2(effect);
    getEffectContrast(effect);
  }
  if (cardiogramPauseSeconds(CARDIOGRAM_PAUSE_ADDR) != packet[7]) EEPROMwrite(CARDIOGRAM_PAUSE_ADDR, packet[7] + 1);
  setPanelWallEffect(MC_TRAIN, packet[12] & 1);
  setPanelWallEffect(MC_AIRPLANE, packet[12] & 2);
  setPanelWallEffect(MC_CARS, packet[12] & 4);
  setPanelWallEffect(MC_CARS_2, packet[12] & 8);
  setPanelWallEffect(MC_SNOWPLOW, packet[12] & 16);
  setPanelWallEffect(MC_UFO, packet[12] & 32);
  if (activeChanged) setTimersForMode(thisMode);
  return commitPanelSettings();
}

static uint32_t effectSyncNumber(const uint8_t *bytes) {
  return uint32_t(bytes[0]) << 24 | uint32_t(bytes[1]) << 16 | uint32_t(bytes[2]) << 8 | bytes[3];
}

static void effectSyncWriteNumber(uint8_t *bytes, uint32_t number) {
  for (uint8_t i = 0; i < 4; ++i) bytes[i] = number >> (24 - 8 * i);
}

static void receiveEffectSync(size_t size, const IPAddress &sender) {
  uint8_t *packet = effectSyncIncoming;
  if (memcmp(packet, "GES1", 4) != 0) return;
  const uint32_t revision = effectSyncNumber(packet + 8);
  const uint32_t session = uint32_t(packet[13]) << 16 | uint32_t(packet[14]) << 8 | packet[15];
  if (!revision || !session) return;
  if (packet[4] == EFFECT_SYNC_ACK && size == EFFECT_SYNC_HEADER &&
      session == effectSyncSession && revision == effectSyncRevision) {
    for (uint8_t index = 0; index < EFFECT_SYNC_PEERS; ++index) {
      if (sender == effectSyncTarget(index)) effectSyncConfirmed |= 1 << index;
    }
  } else if (packet[4] == EFFECT_SYNC_SNAPSHOT && sender == effectSyncSource()) {
    if (session == effectSyncReceivedSession && revision != effectSyncReceivedRevision &&
        revision - effectSyncReceivedRevision >= 0x80000000UL) return;
    if (session != effectSyncReceivedSession || revision != effectSyncReceivedRevision) {
      if (!applyEffectSnapshot(packet, size)) return;
      effectSyncReceivedSession = session;
      effectSyncReceivedRevision = revision;
    }
    packet[4] = EFFECT_SYNC_ACK;
    effectSyncSend(sender, packet, EFFECT_SYNC_HEADER);
  }
}

void pollEffectSync() {
  const uint8_t targets = effectSyncTargetMask();
  if (!wifi_connected || WiFi.status() != WL_CONNECTED ||
      (!targets && effectSyncSource() == IPAddress(0, 0, 0, 0))) {
    if (effectSyncListening) effectSyncRx.stop();
    effectSyncListening = false;
    return;
  }
  if (!effectSyncListening) effectSyncListening = effectSyncRx.begin(EFFECT_SYNC_PORT);
  if (!effectSyncListening) return;
  if (!effectSyncSession) effectSyncSession = uint32_t(random(1, 0x1000000));
  for (uint8_t attempt = 0; attempt < 4; ++attempt) {
    const int size = effectSyncRx.parsePacket();
    if (size <= 0) break;
    if (size < int(EFFECT_SYNC_HEADER) || size > int(sizeof(effectSyncIncoming))) {
      while (effectSyncRx.available()) effectSyncRx.read();
    } else {
      const IPAddress sender = effectSyncRx.remoteIP();
      if (effectSyncRx.read(effectSyncIncoming, size) == size) receiveEffectSync(size, sender);
    }
  }
  if (!targets || effectSyncSource() != IPAddress(0, 0, 0, 0)) return;
  const uint32_t now = millis();
  bool changed = effectSyncRequested;
  if (effectSyncAutomatic() && now - effectSyncCheckAt >= 1000) {
    effectSyncCheckAt = now;
    changed |= !effectSyncRevision || effectSyncDigest() != effectSyncHash;
    // Reconcile after reconnect or reboot, even if the previous revision was acknowledged.
    changed |= now - effectSyncSnapshotAt >= 30000;
  }
  if (changed) {
    if (!commitPanelSettings()) return;
    effectSyncRequested = false;
    effectSyncPending = true;
    effectSyncSnapshotAt = now;
    effectSyncConfirmed = 0;
    effectSyncHash = effectSyncDigest();
    if (!++effectSyncRevision) ++effectSyncRevision;
    uint8_t *packet = effectSyncPacket;
    memcpy(packet, "GES1", 4);
    packet[4] = EFFECT_SYNC_SNAPSHOT;
    packet[5] = USE_SD;
    packet[6] = MAX_EFFECT;
    packet[7] = cardiogramPauseSeconds(CARDIOGRAM_PAUSE_ADDR);
    effectSyncWriteNumber(packet + 8, effectSyncRevision);
    packet[12] = EEPROMread(WALL_EFFECTS_ADDR) & 63;
    packet[13] = effectSyncSession >> 16;
    packet[14] = effectSyncSession >> 8;
    packet[15] = effectSyncSession;
    for (uint8_t effect = 0; effect < MAX_EFFECT; ++effect) {
      const uint16_t address = effectSettingsAddress(effect);
      for (uint8_t field = 0; field < 5; ++field) {
        packet[EFFECT_SYNC_HEADER + size_t(effect) * 5 + field] = EEPROMread(address + field);
      }
    }
  }
  const uint8_t remaining = targets & ~effectSyncConfirmed;
  if (!remaining) effectSyncPending = false;
  if (!effectSyncPending || (!changed && now - effectSyncSentAt < 2000)) return;
  effectSyncSentAt = now;
  for (uint8_t index = 0; index < EFFECT_SYNC_PEERS; ++index) {
    if (remaining & (1 << index)) effectSyncSend(effectSyncTarget(index), effectSyncPacket, EFFECT_SYNC_HEADER + MAX_EFFECT * 5);
  }
}
