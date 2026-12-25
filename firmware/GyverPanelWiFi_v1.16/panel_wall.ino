#include "wall_packet.h"
#include "cars.h"
#include "snowplow.h"
#include "ufo.h"

static WiFiUDP wallUdp;
static bool wallSocket, wallFrameReady, wallDisplay, wallSeen;
static uint32_t wallSession, wallSequence, wallReceivedAt, wallSentAt, wallAckAt;
static uint32_t wallReceivedSession, wallReceivedSequence, wallAckSequence;
static uint32_t wallFirstStateSequence;
static uint8_t wallFrameEffect, wallMirrorBrightness;
static uint8_t wallLastKind = 255, wallLastEffect = 255, wallAppliedKind = 255, wallAppliedEffect = 255;
static uint8_t wallRx[wallwire::headerSize + WALL_MAX_PIXELS * 3];
static uint8_t wallTx[wallwire::headerSize + WALL_MAX_PIXELS * 3];

uint8_t panelWallRole() {
  const uint8_t value = EEPROMread(WALL_SETTINGS_ADDR);
  return value <= WALL_FOLLOWER_LEFT ? value : WALL_OFF;
}

uint8_t panelWallPeerWidth() {
  return EEPROMread(WALL_SETTINGS_ADDR + 1);
}

IPAddress panelWallPeer() {
  return IPAddress(EEPROMread(WALL_SETTINGS_ADDR + 2), EEPROMread(WALL_SETTINGS_ADDR + 3),
                   EEPROMread(WALL_SETTINGS_ADDR + 4), EEPROMread(WALL_SETTINGS_ADDR + 5));
}

static constexpr uint8_t wallFrameModes[] = {MC_TRAIN, MC_AIRPLANE, MC_CARS, MC_CARS_2, MC_SNOWPLOW, MC_UFO};

static uint8_t wallEffectId(uint8_t mode) {
  for (uint8_t i = 0; i < sizeof(wallFrameModes); ++i) {
    if (wallFrameModes[i] == mode) return i + 1;
  }
  return 0;
}

bool panelWallEffectSupported(uint8_t mode) {
  return wallEffectId(mode) != 0;
}

bool panelWallEffectEnabled(uint8_t mode) {
  if (!panelWallEffectSupported(mode)) return false;
  return EEPROMread(WALL_EFFECTS_ADDR) & (1 << (wallEffectId(mode) - 1));
}

void setPanelWallEffect(uint8_t mode, bool enabled) {
  if (!panelWallEffectSupported(mode)) return;
  const uint8_t mask = 1 << (wallEffectId(mode) - 1);
  const uint8_t current = EEPROMread(WALL_EFFECTS_ADDR);
  EEPROMwrite(WALL_EFFECTS_ADDR, enabled ? current | mask : current & ~mask);
  wallFrameReady = false;
}

static bool wallDimensions(uint8_t width, uint8_t height) {
  return width >= 4 && width <= WALL_MAX_WIDTH && height >= 4 &&
         height <= WALL_MAX_WIDTH && uint16_t(width) * height <= WALL_MAX_PIXELS;
}

bool panelWallRendering(uint8_t effect) {
  return !isTurnedOff && wallIsLeader(panelWallRole()) && panelWallEffectEnabled(effect) &&
         wallDimensions(pWIDTH, pHEIGHT) && wallDimensions(panelWallPeerWidth(), pHEIGHT);
}

bool panelWallOwnsDisplay() {
  if (!wallIsFollower(panelWallRole())) return false;
  if (!wallDisplay) {
    wallDisplay = true;
    FastLED.clear(true);
  }
  return true;
}

bool panelWallPeerConfirmed() {
  return wallSeen && millis() - (wallIsFollower(panelWallRole()) ? wallReceivedAt : wallAckAt) < 2000;
}

uint8_t panelWallBrightnessLimit() {
  return wallIsFollower(panelWallRole()) && wallSeen && wallAppliedKind == wallwire::mirror
      ? wallMirrorBrightness : 255;
}

void renderPanelWallFollower() {
  if (wallSeen && wallAppliedKind == wallwire::mirror && !isTurnedOff) customRoutine(thisMode);
}

static bool applyWallMirror(const wallwire::Header &header, const uint8_t *data, size_t size, bool changed) {
  const uint8_t special = data[0];
  const bool text = header.effect == wallwire::textEffect;
  if ((special != 255 && special >= MAX_SPEC_EFFECT) || (text && special != 255) ||
      (!text && removedEffect(header.effect))) return false;

  if (text) {
    char input[wallwire::maxTextBytes + 1];
    const size_t length = size - wallwire::mirrorFields;
    memcpy(input, data + wallwire::mirrorFields, length);
    input[length] = '\0';
    if ((changed || thisMode != MC_TEXT || !standaloneText || fullTextFlag || syncText != input) &&
        !startStandaloneText(String(input), -1)) return false;
  } else if (changed || thisMode != header.effect ||
             specialModeId != (special == 255 ? -1 : special)) {
    resetModes();
    overlayDelayed = false;
    FastLED.clear();
    specialMode = special != 255;
    specialModeId = specialMode ? special : -1;
    specialClock = special == 10;
    set_isNightClock(special == 8);
    set_thisMode(header.effect);
    loadingFlag = true;
    setTimersForMode(thisMode);
    FastLED.setBrightness(specialMode ? data[1] : globalBrightness);
  }

  if (specialMode && specialBrightness != data[1]) FastLED.setBrightness(data[1]);
  specialBrightness = data[1];
  globalColor = uint32_t(data[2]) << 16 | uint32_t(data[3]) << 8 | data[4];
  wallMirrorBrightness = header.brightness;
  set_isTurnedOff(false);
  return true;
}

uint8_t panelWallReportedKind() {
  return wallIsFollower(panelWallRole()) ? wallAppliedKind : wallLastKind;
}

void configurePanelWall(uint8_t role, uint8_t peerWidth, const IPAddress &peer) {
  EEPROMwrite(WALL_SETTINGS_ADDR, role);
  EEPROMwrite(WALL_SETTINGS_ADDR + 1, peerWidth);
  for (uint8_t i = 0; i < 4; ++i) EEPROMwrite(WALL_SETTINGS_ADDR + 2 + i, peer[i]);
}

static void wallSendDatagram(const uint8_t *data, size_t length) {
  if (!wallSocket || !wallUdp.beginPacket(panelWallPeer(), wallwire::port)) return;
  wallUdp.write(data, length);
  wallUdp.endPacket();
}

void pollPanelWall() {
  const uint8_t role = panelWallRole();
  if (role == WALL_OFF) return;
  if (!wifi_connected || WiFi.status() != WL_CONNECTED) {
    if (wallSocket) wallUdp.stop();
    wallSocket = false;
  } else if (!wallSocket) {
    wallSocket = wallUdp.begin(wallwire::port);
    if (!wallSession) wallSession = (uint32_t(random(1, 0x7fffffff)) << 1) | 1;
  }
  if (wallIsFollower(role) && wallSeen && millis() - wallReceivedAt >= 2000) {
    wallSeen = false;
    set_isTurnedOff(true);
    FastLED.clear(true);
    setPanelPower(false);
  }
  if (!wallSocket) return;
  for (uint8_t attempt = 0; attempt < 4; ++attempt) {
    const int size = wallUdp.parsePacket();
    if (size <= 0) break;
    const bool paired = wallUdp.remoteIP() == panelWallPeer() && wallUdp.remotePort() == wallwire::port;
    if (!paired || size < int(wallwire::headerSize) || size > int(sizeof(wallRx))) {
      while (wallUdp.available()) wallUdp.read();
      continue;
    }
    if (wallUdp.read(wallRx, size) != size) continue;
    wallwire::Header header;
    if (!wallwire::decode(wallRx, size, header)) continue;
    const uint32_t now = millis();
    if (wallIsLeader(role)) {
      if (header.type == wallwire::ack && header.session == wallSession &&
          header.kind == wallLastKind && header.effect == wallLastEffect &&
          !wallwire::newer(header.sequence, wallSequence) &&
          !wallwire::newer(wallFirstStateSequence, header.sequence) &&
          (!wallSeen || wallwire::newer(header.sequence, wallAckSequence))) {
        wallAckSequence = header.sequence;
        wallAckAt = now;
        wallSeen = true;
      }
      continue;
    }
    if (header.type != wallwire::state) continue;
    if (header.kind == wallwire::frame &&
        (header.width != pWIDTH || header.height != pHEIGHT || !wallDimensions(pWIDTH, pHEIGHT) ||
         (header.effect < 1 || header.effect > sizeof(wallFrameModes)))) continue;
    if (header.session == wallReceivedSession && !wallwire::newer(header.sequence, wallReceivedSequence)) continue;
    const bool changed = !wallSeen || header.kind != wallAppliedKind ||
                         header.effect != wallAppliedEffect || header.session != wallReceivedSession;
    if (header.kind == wallwire::mirror &&
        !applyWallMirror(header, wallRx + wallwire::headerSize, size - wallwire::headerSize, changed)) continue;
    wallReceivedSession = header.session;
    wallReceivedSequence = header.sequence;
    wallReceivedAt = now;
    wallSeen = true;
    wallDisplay = true;
    const bool lit = header.kind == wallwire::frame || header.kind == wallwire::mirror;
    set_isTurnedOff(!lit);
    setPanelPower(lit);
    if (header.kind == wallwire::frame) {
      if (changed || thisMode != wallFrameModes[header.effect - 1]) {
        resetModes();
        overlayDelayed = false;
        set_thisMode(wallFrameModes[header.effect - 1]);
      }
      const uint8_t *rgb = wallRx + wallwire::headerSize;
      for (uint8_t y = 0; y < header.height; ++y) {
        for (uint8_t x = 0; x < header.width; ++x, rgb += 3) {
          drawPixelXY(x, y, CRGB(rgb[0], rgb[1], rgb[2]));
        }
      }
      FastLED.show(min(globalBrightness, header.brightness));
    } else if (changed && !lit) {
      FastLED.clear(true);
    }
    wallAppliedKind = header.kind;
    wallAppliedEffect = header.effect;
    if (changed || now - wallAckAt >= 250) {
      wallAckAt = now;
      header.type = wallwire::ack;
      wallwire::encode(wallTx, header);
      wallSendDatagram(wallTx, wallwire::headerSize);
    }
  }
}

void sendPanelWall() {
  if (!wallIsLeader(panelWallRole()) || !wallSocket) return;
  const uint32_t now = millis();
  const uint8_t effect = thisMode;
  const size_t textBytes = thisMode == MC_TEXT && standaloneText ? standaloneTextBytes(syncText) : 0;
  const uint8_t kind = isTurnedOff ? wallwire::dark :
      panelWallRendering(effect) ? wallwire::frame :
      (!removedEffect(thisMode) || textBytes) ? wallwire::mirror : wallwire::solo;
  const uint8_t wireEffect = kind == wallwire::frame ? wallEffectId(effect) :
                             kind == wallwire::mirror && textBytes ? wallwire::textEffect : effect;
  const bool changed = kind != wallLastKind || wireEffect != wallLastEffect;
  if (kind == wallwire::frame && (!wallFrameReady || wallFrameEffect != effect)) return;
  if (!changed && (now - wallSentAt < (kind == wallwire::frame ? 32 : 250))) return;
  if (changed) {
    wallSeen = false;
    wallFirstStateSequence = wallSequence + 1;
  }
  wallLastKind = kind;
  wallLastEffect = wireEffect;
  wallSentAt = now;
  const uint8_t width = kind == wallwire::frame ? panelWallPeerWidth() : 0;
  const uint8_t height = kind == wallwire::frame ? pHEIGHT : 0;
  const wallwire::Header header = {wallwire::state, kind, wireEffect, width, height,
                                   kind == wallwire::mirror ? globalBrightness : panelOutputBrightness(),
                                   wallSession, ++wallSequence};
  wallwire::encode(wallTx, header);
  size_t payload = uint16_t(width) * height * 3;
  if (kind == wallwire::mirror) {
    uint8_t *data = wallTx + wallwire::headerSize;
    data[0] = specialMode ? uint8_t(specialModeId) : 255;
    data[1] = specialBrightness;
    data[2] = globalColor >> 16;
    data[3] = globalColor >> 8;
    data[4] = globalColor;
    memcpy(data + wallwire::mirrorFields, syncText.c_str(), textBytes);
    payload = wallwire::mirrorFields + textBytes;
  }
  wallSendDatagram(wallTx, wallwire::headerSize + payload);
  wallFrameReady = false;
}

static CRGB travelColor(char pixel, CRGB body, uint8_t light) {
  switch (pixel) {
    case 'H': return CRGB(light, light, light / 3);
    case 'W': return CRGB(light / 2, light, light);
    case 'D': return CRGB(light / 6, light / 7, light / 5);
    case 'R': return CRGB(light, light / 9, 0);
    case 'S': return CRGB(light / 6, light / 5, light / 4);
    case 'K': return CRGB(light / 3, light / 3, light / 2);
    case 'O': return CRGB(light, light / 2, light / 5);
    default: body.nscale8_video(light); return body;
  }
}

// Биты 3–6 флагов эффекта переносятся вместе с настройками при синхронизации.
constexpr uint8_t AIRCRAFT_DIRECTION_MASK = 0x78;

uint8_t panelAircraftDirection() {
  const uint8_t direction = (EEPROMread(effectSettingsAddress(MC_AIRPLANE) + 1) & AIRCRAFT_DIRECTION_MASK) >> 3;
  return direction < 4 ? direction : AIRCRAFT_AUTO;
}

void setPanelAircraftDirection(uint8_t direction) {
  const uint16_t address = effectSettingsAddress(MC_AIRPLANE) + 1;
  EEPROMwrite(address, (EEPROMread(address) & ~AIRCRAFT_DIRECTION_MASK) | (direction << 3));
}

// «Самолёт». P1 — размер, P2 — палитра. Направление задаёт ось полёта
// и поворот самолёта на одиночной матрице или на общем полотне.
static void renderPanelAircraft(bool panoramic, uint8_t width, uint32_t now) {
  static const char aircraft[][12] = {
    "HBBBBWWWWBR", "..BBBBBBBB.", "....WW...B.", ".....W....."
  };
  static const uint32_t palette[] = {0x3689FF, 0xF84C36, 0x38C86B, 0xEFBD35, 0x9E59F1, 0xE6F3FF};
  // Единичные векторы в формате Q8, ось Y направлена вверх.
  static const int16_t vectors[][2] = {
    {-256,0}, {256,0}, {0,256}, {0,-256}
  };
  static uint32_t started;
  static uint8_t direction, previousSetting, previousWidth, previousHeight;
  const uint8_t setting = panelAircraftDirection();
  if (loadingFlag || setting != previousSetting || width != previousWidth || pHEIGHT != previousHeight) {
    started = now;
    direction = setting == AIRCRAFT_AUTO ? random8(4) : setting;
    previousSetting = setting;
    previousWidth = width;
    previousHeight = pHEIGHT;
    loadingFlag = false;
  }

  const uint8_t size = (uint16_t(getEffectScaleParamValue(MC_AIRPLANE)) * 4 + 127) / 255;
  const int length = 11 + size;
  const uint16_t stepTime = 45 + uint16_t(getEffectSpeedValue(MC_AIRPLANE)) * 2;
  const int centerX = (width - 1) * 128;
  const int centerY = (pHEIGHT - 1) * 128;
  int dx, dy, extent;
  const auto setAxis = [&]() {
    dx = vectors[direction][0];
    dy = vectors[direction][1];
    extent = (abs(dx) * centerX + abs(dy) * centerY + 255) / 256;
  };
  setAxis();
  uint32_t elapsed = now - started;
  const uint32_t duration = (2 * ((extent + 255) / 256) + length + 4) * uint32_t(stepTime);
  if (elapsed >= duration) {
    if (setting == AIRCRAFT_AUTO) {
      const uint8_t next = random8(3);
      direction = next >= direction ? next + 1 : next;
      elapsed = 0;
      setAxis();
    } else {
      elapsed %= duration;
    }
    started = now - elapsed;
  }

  const int nose = -extent - 256 + int(elapsed / stepTime) * 256;
  const int span = direction < 2 ? pHEIGHT : direction < 4 ? width : min(width, pHEIGHT);
  const int halfWing = min(3 + (size >= 2), max(0, (span - 1) / 2));
  constexpr uint8_t light = 255;
  const CRGB body = palette[panelPaletteIndex(getEffectScaleParamValue2(MC_AIRPLANE))];
  FastLED.clear();
  uint8_t *rgb = wallTx + wallwire::headerSize;
  const uint8_t localStart = panoramic && panelWallRole() == WALL_LEADER_RIGHT ? panelWallPeerWidth() : 0;
  const int originX = dx == 0 ? (width - 1) / 2 * 256 : centerX;
  const int originY = dy == 0 ? (pHEIGHT - 1) / 2 * 256 : centerY;
  for (uint8_t y = 0; y < pHEIGHT; ++y) {
    const int ry = int(y) * 256 - originY;
    for (uint8_t x = 0; x < width; ++x) {
      const int rx = int(x) * 256 - originX;
      const int along = nose - (dx * rx + dy * ry) / 256 + 128;
      const int across = abs((-dy * rx + dx * ry) / 256);
      CRGB color = CRGB::Black;
      if (along >= 0 && along < length * 256 && across <= halfWing * 256 + 128) {
        const int row = halfWing ? min(3, (across * 3 + halfWing * 128 - 1) / (halfWing * 256)) : 0;
        const char pixel = aircraft[row][(along / 256) * 11 / length];
        if (pixel != '.') color = travelColor(pixel, body, light);
      }
      if (x >= localStart && x - localStart < pWIDTH) drawPixelXY(x - localStart, y, color);
      else {
        *rgb++ = color.r;
        *rgb++ = color.g;
        *rgb++ = color.b;
      }
    }
  }
  if (panoramic) {
    wallFrameReady = true;
    wallFrameEffect = MC_AIRPLANE;
  }
}

void renderPanelTravel(uint8_t mode) {
  static uint32_t start;
  static uint8_t previousMode;
  static uint8_t previousWidth;
  const uint32_t now = millis();
  const bool panoramic = mode == thisMode && panelWallRendering(mode);
  const uint8_t width = pWIDTH + (panoramic ? panelWallPeerWidth() : 0);
  if (mode == MC_CARS || mode == MC_CARS_2 || mode == MC_SNOWPLOW || mode == MC_UFO) {
    FastLED.clear();
    const uint8_t peerWidth = panoramic ? panelWallPeerWidth() : 0;
    const uint8_t localStart = panoramic && panelWallRole() == WALL_LEADER_RIGHT ? peerWidth : 0;
    uint8_t *remote = wallTx + wallwire::headerSize;
    if (panoramic) memset(remote, 0, size_t(peerWidth) * pHEIGHT * 3);
    const auto plot = [&](int16_t x, int16_t y, CRGB color) {
      if (x >= localStart && x - localStart < pWIDTH) {
        drawPixelXY(x - localStart, y, color);
      } else {
        const uint8_t remoteX = localStart ? x : x - pWIDTH;
        uint8_t *pixel = remote + (uint16_t(y) * peerWidth + remoteX) * 3;
        pixel[0] = color.r;
        pixel[1] = color.g;
        pixel[2] = color.b;
      }
    };
    if (mode == MC_CARS_2) renderSingleRoad(width, plot);
    else if (mode == MC_SNOWPLOW) renderSnowplow(width, plot);
    else if (mode == MC_UFO) renderUfo(width, plot);
    else renderCars(width, plot);
    if (panoramic) {
      wallFrameReady = true;
      wallFrameEffect = mode;
    }
    return;
  }
  if (mode == MC_AIRPLANE) {
    renderPanelAircraft(panoramic, width, now);
    return;
  }
  if (loadingFlag || mode != previousMode || width != previousWidth) {
    loadingFlag = false;
    previousMode = mode;
    previousWidth = width;
    start = now;
  }

  // 118/119 «Паровозик» (MC_TRAIN).
  // Паровоз с вагонами движется справа налево над рельсами.
  // P1 — число вагонов (1–5). Цвет состава выбирается в веб-интерфейсе. Скорость регулирует шаг перемещения.
  // Поддерживает общее полотно.
  static const char locomotive[][13] = {
    "....S.......", "..SS........", ".KKK...BBBBB", "..K....BWWWB",
    "HBBBBBBBWWWB", ".BBBBBBBBBBD", "..OK..OK..OK", "..OO..OO..OO"
  };
  static const char carriage[][10] = {
    ".BBBBBBB.", "BWWBWBWWB", "BWWBWBWWB", "BBBBBBBBB", ".OO...OO."
  };
  constexpr int engineWidth = sizeof(locomotive[0]) - 1;
  constexpr int carStep = sizeof(carriage[0]);
  constexpr int engineHeight = sizeof(locomotive) / sizeof(locomotive[0]);
  constexpr int carHeight = sizeof(carriage) / sizeof(carriage[0]);
  const uint8_t density = getEffectScaleParamValue(mode);
  const uint8_t hue = getEffectScaleParamValue2(mode);
  constexpr uint8_t light = 255;
  const uint8_t cars = 1 + (uint16_t(density) * 4 + 127) / 255;
  const CRGB body = panelExtraColor(TRAIN_RGB, getColorInt(CHSV(hue, 220, 255)));
  const int length = engineWidth + cars * carStep;
  const uint16_t stepTime = 45 + uint16_t(getEffectSpeedValue(mode)) * 2;
  const uint32_t duration = uint32_t(width + length + 4) * stepTime;
  const uint32_t elapsed = (now - start) % duration;
  start = now - elapsed;
  const int nose = width + 1 - int(elapsed / stepTime);
  const int baseline = max(0, (int(pHEIGHT) - engineHeight) / 3);
  FastLED.clear();
  uint8_t *rgb = wallTx + wallwire::headerSize;
  const uint8_t localStart = panoramic && panelWallRole() == WALL_LEADER_RIGHT ? panelWallPeerWidth() : 0;
  for (uint8_t y = 0; y < pHEIGHT; ++y) {
    const int row = y - baseline;
    for (uint8_t x = 0; x < width; ++x) {
      const int offset = x - nose;
      char pixel = '.';
      if (offset >= 0 && offset < engineWidth && row >= 0 && row < engineHeight) {
        pixel = locomotive[engineHeight - 1 - row][offset];
      }
      if (offset >= engineWidth && offset < length && row >= 0 && row < carHeight) {
        const int carX = (offset - engineWidth) % carStep;
        pixel = carX == 0 ? (row == 1 ? 'D' : '.') : carriage[carHeight - 1 - row][carX - 1];
      }
      CRGB color = pixel == '.' ? CRGB::Black : travelColor(pixel, body, light);
      if (pixel == '.' && row == -1) color = CRGB(12, 12, 15);
      if (x >= localStart && x - localStart < pWIDTH) drawPixelXY(x - localStart, y, color);
      else {
        *rgb++ = color.r;
        *rgb++ = color.g;
        *rgb++ = color.b;
      }
    }
  }
  if (panoramic) {
    wallFrameReady = true;
    wallFrameEffect = mode;
  }
}
