#if defined(ESP8266)
#include <ESP8266WebServer.h>
#include <Updater.h>
static ESP8266WebServer panelHttp(80);
#else
#include <WebServer.h>
#include <Update.h>
static WebServer panelHttp(80);
#endif
#include "panel_web.h"
#include "panel_preferences.h"
#include <errno.h>

static uint32_t panelRestartAt;
static bool panelRestartPending;
bool panelFirmwareBusy();

static void panelJson(const JsonDocument &doc) {
  String response;
  if (doc.overflowed() || !response.reserve(measureJson(doc))) {
    DEBUG(F("[HTTP] JSON unavailable, free heap="));
    DEBUGLN(ESP.getFreeHeap());
    panelHttp.send_P(503, PSTR("text/plain"), PSTR("JSON response unavailable"));
    return;
  }
  serializeJson(doc, response);
  panelHttp.sendHeader("Cache-Control", "no-store");
  panelHttp.send(200, "application/json", response);
}

static void panelError(int status, const char *message) {
  panelHttp.send(status, "text/plain; charset=utf-8", message);
}

static int panelNumber(const char *key, int maximum) {
  const String value = panelHttp.arg(key);
  if (!value.length() || value.length() > 5) return -1;
  for (size_t i = 0; i < value.length(); ++i) {
    if (value[i] < '0' || value[i] > '9') return -1;
  }
  long number = value.toInt();
  return number <= maximum ? int(number) : -1;
}

String panelEffectControl(uint8_t effect, bool second) {
  if (isWindowEffect(effect)) return F("X");
  switch (effect) {
    case MC_BALL: return second ? F("X") : F("Размер кубика");
    case MC_RAINBOW: return second ? getParam2ForMode(effect) : String(F("Градиент"));
    case MC_SNOW: case MC_MATRIX: case MC_MATRIX_LEGACY: case MC_BALLS: case MC_TRAFFIC: case MC_STARFALL: case MC_SPARKLES:
    case MC_NOISE_MADNESS: case MC_NOISE_CLOUD: case MC_NOISE_LAVA:
    case MC_NOISE_PLASMA: case MC_NOISE_RAINBOW: case MC_NOISE_RAINBOW_STRIP:
    case MC_NOISE_ZEBRA: case MC_NOISE_FOREST: case MC_NOISE_OCEAN: case MC_LIGHTERS:
      return second ? getParam2ForMode(effect) : String(F("Заполнение"));
    case MC_FIRE: case MC_SLIDE: case MC_FIREWORKS_GLITTER: return F("X");
    case MC_FIREWORKS_VOLLEY: return second ? F("Максимальная пауза") : F("Минимальная пауза");
    case MC_STARS2: return second ? getParam2ForMode(effect) : String(F("X"));
    case MC_CYCLON: return second ? getParam2ForMode(effect) : String(F("Скорость затухания"));
    case MC_RAIN: return second ? F("X") : F("Вероятность ливня");
    case MC_PATTERNS: return second ? getParam2ForMode(effect) : String(F("L>0>Переменное движение,Снизу вверх,Сверху вниз,Справа налево,Слева направо"));
    case MC_ANALYZER: return second ? F("L>0>Имитация музыки,Бегущая волна,Пульс,Радуга,Авто") : F("X");
    case MC_STARS: return second ? getParam2ForMode(effect) : String(F("X"));
    case MC_CLOCK:
    case MC_FILL_COLOR:
    case MC_RAINBOW3: return F("X");
    case MC_CHRISTMAS_TREE: return second ? F("Оттенок гирлянды") : F("Плотность огоньков");
    case MC_TENNIS_DEMO: return second ? F("Оттенок ракеток") : F("Размер ракеток");
    case MC_NEON_TORUS: return second ? F("Смещение оттенка") : F("Толщина кольца");
    case MC_TRAIN: case MC_AIRPLANE: case MC_PLANET_3D: case MC_CARS:
    case MC_HOLO_TUNNEL: case MC_RUNNING_GHOST: return F("X");
    case MC_TETRIS_RAIN: return second ? F("L>0>Случайная (3–6),3 пикселя,4 пикселя,5 пикселей,6 пикселей") : F("Высота слоя");
    case MC_PYRAMID_3D: return second ? F("Оттенок граней") : F("Размер пирамиды");
    case MC_CUBE_3D: case MC_NEON_WAVE: return F("X");
    case MC_MATRIX_CARDIOGRAM: return second ? F("L>0>Влево,Вправо,Авто") : F("X");
    case MC_MATRIX_SPIRAL_ORBITS: return second ? F("L>0>По часовой,Против часовой,Авто") : F("X");
    case MC_PALETTE_BEAT:
      return second ? F("L>0>Красный,Синий,Зелёный,Фиолетовый,Оранжевый,Бирюзовый,Авто") : F("X");
    case MC_MAP_TWINKLE: return second ? F("Яркость элементов") : F("X");
    case MC_MATRIX_COLOR_WAVE: return second ? F("Толщина волны") : F("Размер волны");
    case MC_PLANET_ORBITS: return second ? F("Смещение оттенка") : F("X");
    case MC_GREEN_RADAR: return second ? F("Длина послесвечения") : F("Количество отметок");
    case MC_VERTICAL_DNA: return second ? F("Шаг перемычек") : F("Частота витков");
    case MC_RAINBOW_RIBBON: return second ? F("Ширина ленты") : F("Длина ленты");
    case MC_COLOR_PINWHEEL: return second ? F("Ширина лучей") : F("Число лучей");
    case MC_CARDIOGRAM_SWEEP: return F("X");
    case MC_CARDIOGRAM_LEGACY: return second ? F("Яркость сетки") : F("Длина следа");
    case MC_BLUE_GALAXY: return second ? F("Неровность колец") : F("Число колец");
  }
  if (effect >= MC_GENERATIVE_FIRST && effect < MC_GREEN_RADAR) return second ? F("Смещение оттенка") : F("X");
  return second ? getParam2ForMode(effect) : getParamForMode(effect);
}

static const __FlashStringHelper* panelStyleTitle(uint8_t effect) {
  switch (effect) {
    case MC_PALETTE_BEAT: return F("Цвет фона");
    case MC_RAINBOW: case MC_PRIZMATA: case MC_MATRIX_SPIRAL_ORBITS: case MC_MATRIX_CARDIOGRAM: return F("Направление");
    case MC_ARROWS: case MC_STARS: return F("Режим");
    case MC_IMAGE: return F("Анимация");
    case MC_STARS2: case MC_TRAFFIC: return F("Вариант");
    case MC_PATTERNS: return F("Узор");
    case MC_RUBIK: return F("Режим сборки");
    case MC_ANALYZER: return F("Эффект спектрума");
    case MC_TETRIS_RAIN: return F("Высота прыжков");
    default: return F("Вариант / параметр 2");
  }
}

static bool panelEffectUsesSpeed(uint8_t effect) {
  switch (effect) {
    case MC_CLOCK:
    case MC_FILL_COLOR:
    case MC_PACIFICA:
    case MC_SHADOWS:
    case MC_IMAGE:
    case MC_SINELON:
    case MC_SINELON2:
    case MC_JUGGLE:
    case MC_CONFETTI:
    case MC_BPM:
    case MC_PRIDE:
    case MC_TWINKLE2:
    case MC_SOFTTWINKLES:
    case MC_MOUNTAIN:
    case MC_BRIAN_RAINBOW: return false;
    default: return true;
  }
}

// Keep the effect response independent of a large contiguous heap allocation.
class PanelJsonWriter {
 public:
  explicit PanelJsonWriter(WiFiClient &client) : client(client) {}

  size_t write(uint8_t byte) {
    return write(&byte, 1);
  }

  size_t write(const uint8_t *data, size_t length) {
    size_t copied = 0;
    while (copied < length && !failed) {
      const size_t count = min(length - copied, sizeof(buffer) - used);
      memcpy(buffer + used, data + copied, count);
      copied += count;
      used += count;
      if (used == sizeof(buffer)) flush();
    }
    return copied;
  }

  void flush() {
    if (used && !failed) failed = client.write(buffer, used) != used;
    used = 0;
  }

 private:
  WiFiClient &client;
  uint8_t buffer[128];
  size_t used = 0;
  bool failed = false;
};

static void panelSettings(uint8_t effect) {
  StaticJsonDocument<1024> doc;
  doc["id"] = effect;
  doc["speedEnabled"] = panelEffectUsesSpeed(effect);
  if (effect == MC_FILL_COLOR) {
    doc["lampColor"] = globalColor;
    doc["lampAutoColor"] = lampAutoColorEnabled();
    doc["lampColorSpeed"] = lampColorSpeed();
  }
  if (effect == MC_CLOCK) {
    doc["clockColor"] = clockStoredColor();
    doc["clockEffectMode"] = clockEffectColorMode();
    JsonArray colors = doc["clockSymbols"].to<JsonArray>();
    for (uint8_t i = 0; i < 5; ++i) colors.add(clockSymbolColor(i));
  }
  if (panelWallEffectSupported(effect)) doc["wall"] = panelWallEffectEnabled(effect);

  doc["autoplay"] = getEffectUsage(effect);
  doc["demoAllowed"] = demoEffectAllowed(effect);
  doc["textOverlay"] = getEffectTextOverlayUsage(effect);
  doc["clockOverlay"] = getEffectClockOverlayUsage(effect);
  doc["speed"] = 255 - getEffectSpeed(effect);
  doc["contrast"] = getEffectContrast(effect);
  const uint8_t density = getScaleForEffect(effect);
  doc["density"] = density;
  if (effect == MC_FIREWORKS_VOLLEY) doc["fireworksLimit"] = fireworksVolleyLimit();
  if (effect == MC_PLANET_ORBITS) doc["orbitPlanets"] = orbitPlanetCount(density);
  if (effect == MC_CARDIOGRAM_LEGACY) doc["pause"] = cardiogramPauseSeconds(CARDIOGRAM_LEGACY_PAUSE_ADDR);
  if (effect == MC_COLOR_PINWHEEL) {
    doc["pinwheelRays"] = referenceEffectOption(effect, 3) ? 0 : pinwheelRayCount(density);
  }
  if (effect == MC_BLUE_GALAXY) doc["galaxyRings"] = galaxyRingCount(density);
  if (effect == MC_RAINBOW_RIBBON) {
    doc["ribbonOrientation"] = referenceEffectOption(effect, 3);
    doc["ribbonMovement"] = referenceEffectOption(effect, 5);
  }
  if (effect == MC_GREEN_RADAR) {
    doc["radarMarks"] = radarMarkCount(density);
    doc["radarBrightness"] = radarSettings[1];
    doc["radarColorMode"] = radarSettings[2];
    doc["radarColor"] = (uint32_t(radarSettings[3]) << 16) | (uint32_t(radarSettings[4]) << 8) | radarSettings[5];
    doc["radarGrid"] = bool(radarSettings[6] & RADAR_GRID_ENABLED);
    doc["radarGridBrightness"] = radarSettings[6] & ~RADAR_GRID_ENABLED;
    doc["radarGridLimit"] = RADAR_GRID_MAX;
    doc["radarGridColor"] = (uint32_t(radarSettings[7]) << 16) | (uint32_t(radarSettings[8]) << 8) | radarSettings[9];
  }
  if (effect == MC_AIRPLANE) {
    doc["aircraftDirection"] = panelAircraftDirection();
    doc["aircraftPalette"] = panelPaletteIndex(getScaleForEffect2(effect));
    doc["aircraftPanelHeight"] = pHEIGHT;
    doc["aircraftSize"] = 11 + (uint16_t(density) * 4 + 127) / 255;
  }
  if (effect == MC_TRAIN) {
    doc["trainCars"] = 1 + (uint16_t(density) * 4 + 127) / 255;
    doc["trainColor"] = panelExtraColor(TRAIN_RGB, getColorInt(CHSV(getScaleForEffect2(effect), 220, 255)));
  }
  if (effect == MC_CARDIOGRAM_SWEEP) {
    doc["pause"] = cardiogramPauseSeconds(CARDIOGRAM_PAUSE_ADDR);
    doc["ecgGrid"] = !(panelEffectFlags() & ECG_GRID_OFF);
    doc["ecgGridColor"] = panelExtraColor(ECG_GRID_RGB, 0xFF1800);
    doc["ecgRandom"] = bool(panelEffectFlags() & ECG_RANDOM);
    doc["ecgPulses"] = panelPulseMode(density);
    doc["ecgMaxPulses"] = panelMaxPulses();
    doc["ecgGridLimit"] = ECG_GRID_MAX;
  }
  if (effect == MC_BALL) {
    doc["cubeMaxSize"] = cubeMaxSize();
    doc["cubeSize"] = cubeSizeFromScale(density);
    doc["cubeColorMode"] = EEPROMread(CUBE_COLOR_MODE_ADDR) == 1;
    doc["cubeColor"] = readEffectRgb(CUBE_COLOR_ADDR, 0xFFFFFF);
  }
  if (effect == MC_FIRE) doc["fireColor"] = getColorInt(fireBaseColor());
  if (effect == MC_RUBIK) doc["rubikArea"] = rubikAreaPercent();
  if (effect == MC_STARFALL) doc["reverseDensity"] = true;
  if (effect == MC_STARS) {
    doc["starsColors"] = map8(255 - density, 1, 12);
    doc["starsColor"] = readEffectRgb(STARS_COLOR_ADDR, 0xFFF4DC);
  }
  if (effect == MC_STARS2) doc["curtainColor"] = readEffectRgb(CURTAIN_COLOR_ADDR,
      getColorInt(CHSV(density, 255, 255)));
  if (effect == MC_SLIDE) doc["slideSeconds"] = map8(255 - density, 1, 30);
  if (effect == MC_PAINTBALL) doc["paintballs"] = 5 - map8(255 - density, 1, 4);
  if (effect == MC_TETRIS_RAIN) doc["tetrisRainRows"] = tetrisRainRows(density);
  if (effect == MC_ANALYZER) doc["spectrumBars"] = map8(density, 2, 5);
  if (effect == MC_PATTERNS) doc["patternDirection"] = map8(density, 0, 4);
  if (effect == MC_RUBIK) doc["rubikSize"] = rubikSizeFromScale(density);
  doc["styleTitle"] = String(panelStyleTitle(effect));
  const uint8_t style = getScaleForEffect2(effect);
  doc["style"] = (effect == MC_MATRIX_SPIRAL_ORBITS || effect == MC_MATRIX_CARDIOGRAM) && style > 2 ? 0 : style;
  doc["densityControl"] = panelEffectControl(effect, false);
  doc["styleControl"] = panelEffectControl(effect, true);
  if (doc.overflowed()) {
    panelError(500, "Описание настроек эффекта не поместилось в JSON");
    return;
  }
  panelHttp.sendHeader("Cache-Control", "no-store");
  panelHttp.setContentLength(measureJson(doc));
  panelHttp.send_P(200, PSTR("application/json"), PSTR(""));
  WiFiClient client = panelHttp.client();
  PanelJsonWriter writer(client);
  serializeJson(doc, writer);
  writer.flush();
}

static void panelPinsStatus() {
  StaticJsonDocument<1280> doc;
  const auto &config = panelPinConfig();
  const uint16_t modules = panelDataModules();
  doc["modules"] = modules;
  if (modules > 1 && modules <= PANEL_MAX_DATA_PINS) {
    uint8_t positions[PANEL_MAX_DATA_PINS] = {};
    for (uint8_t row = 0; row < mHEIGHT; ++row) {
      for (uint8_t column = 0; column < mWIDTH; ++column) {
        const int index = getPixelNumber(column * sWIDTH, row * sHEIGHT);
        if (index >= 0) {
          const uint16_t module = index / (uint16_t(sWIDTH) * sHEIGHT);
          if (module < modules) positions[module] = (mHEIGHT - 1 - row) * mWIDTH + column + 1;
        }
      }
    }
    auto positionsJson = doc["positions"].to<JsonArray>();
    for (uint8_t module = 0; module < modules; ++module) positionsJson.add(positions[module]);
    doc["columns"] = mWIDTH;
  }
  doc["power"] = config.power;
  doc["powerActiveLow"] = config.powerActiveLow;
  doc["powerButtonActiveHigh"] = config.powerButtonActiveHigh;
  auto data = doc["data"].to<JsonArray>();
  for (uint8_t i = 0; i < config.dataCount; ++i) data.add(config.data[i]);
  auto buttons = doc["buttons"].to<JsonArray>();
  for (int gpio : config.button) buttons.add(gpio);
  auto dataChoices = doc["dataChoices"].to<JsonArray>();
  auto powerChoices = doc["powerChoices"].to<JsonArray>();
  auto buttonChoices = doc["buttonChoices"].to<JsonArray>();
  for (int gpio = 0; gpio <= 39; ++gpio) {
    if (panelGpioAllowed(gpio)) dataChoices.add(gpio);
    if (panelPowerGpioAllowed(gpio)) powerChoices.add(gpio);
    if (panelButtonGpioAllowed(gpio)) buttonChoices.add(gpio);
  }
  panelJson(doc);
}

static bool panelPinArguments(PanelPinConfig &config) {
  const int count = panelNumber("dataCount", PANEL_MAX_DATA_PINS);
  const int power = panelNumber("powerPin", 40);
  const int powerActiveLow = panelNumber("powerActiveLow", 1);
  const int powerButtonActiveHigh = panelNumber("powerButtonActiveHigh", 1);
  if (count < 1 || power < 0 || powerActiveLow < 0 || powerButtonActiveHigh < 0) return false;
  config.dataCount = count;
  config.power = power - 1;
  config.powerActiveLow = powerActiveLow;
  config.powerButtonActiveHigh = powerButtonActiveHigh;
  for (uint8_t i = 0; i < config.dataCount; ++i) {
    const int pin = panelNumber((String("data") + i).c_str(), 40);
    if (pin < 1) return false;
    config.data[i] = pin - 1;
  }
  for (uint8_t i = 0; i < PANEL_BUTTON_COUNT; ++i) {
    const int pin = panelNumber((String("button") + i).c_str(), 40);
    if (pin < 0) return false;
    config.button[i] = pin - 1;
  }
  return checkPanelPins(config);
}

static void panelStatus() {
  StaticJsonDocument<640> doc;
  doc["freeHeap"] = ESP.getFreeHeap();
#if defined(ESP8266)
  doc["maxFreeBlock"] = ESP.getMaxFreeBlockSize();
#endif
  doc["version"] = FIRMWARE_VER;
  doc["effect"] = thisMode;
  doc["scrollingText"] = thisMode == MC_TEXT && standaloneText;
  doc["randomText"] = randomStandaloneText;
  doc["brightness"] = globalBrightness;
  doc["on"] = !isTurnedOff;
  doc["width"] = pWIDTH;
  doc["height"] = pHEIGHT;
  doc["segmentWidth"] = sWIDTH;
  doc["segmentHeight"] = sHEIGHT;
  doc["columns"] = mWIDTH;
  doc["rows"] = mHEIGHT;
  doc["segmentAngle"] = mANGLE;
  doc["segmentDirection"] = mDIRECTION;
  doc["segmentLayout"] = mTYPE;
  doc["angle"] = sCONNECTION_ANGLE;
  doc["direction"] = sSTRIP_DIRECTION;
  doc["layout"] = sMATRIX_TYPE;
  doc["gpio"] = panelLedGpio();
  JsonArray pins = doc["gpioChoices"].to<JsonArray>();
  for (int gpio = 0; gpio <= 39; ++gpio) if (panelGpioAllowed(gpio)) pins.add(gpio);
#if defined(ESP8266)
  doc["nodeMcu"] = true;
#endif
  doc["game"] = thisMode == MC_MAZE || thisMode == MC_SNAKE || thisMode == MC_TETRIS || thisMode == MC_ARKANOID;
  panelJson(doc);
}

void resetPanelEffect(uint8_t effect) {
  set_EffectUsage(effect, defaultEffectUsage(effect));
  set_EffectTextOverlayUsage(effect, false);
  set_EffectClockOverlayUsage(effect, false);
  setPanelWallEffect(effect, false);
  if (effect == MC_FILL_COLOR) {
    set_globalColor(DEFAULT_LAMP_COLOR);
    EEPROMwrite(LAMP_AUTO_COLOR_ADDR, 0);
    EEPROMwrite(LAMP_COLOR_SPEED_ADDR, DEFAULT_LAMP_COLOR_SPEED + 1);
  }
  if (effect == MC_AIRPLANE) setPanelAircraftDirection(0);
  if (effect == MC_FIREWORKS_VOLLEY) setReferenceEffectOption(effect, 3, 0);
  if (effect == MC_COLOR_PINWHEEL || effect == MC_RAINBOW_RIBBON) setReferenceEffectOption(effect, 3, 0);
  if (effect == MC_RAINBOW_RIBBON) setReferenceEffectOption(effect, 5, 0);
  if (effect == MC_TRAIN) savePanelEffectFlags(panelEffectFlags() & ~TRAIN_RGB);
  if (effect == MC_CARDIOGRAM_LEGACY) EEPROMwrite(CARDIOGRAM_LEGACY_PAUSE_ADDR, CARDIOGRAM_PAUSE_DEFAULT + 1);
  if (effect == MC_CARDIOGRAM_SWEEP) {
    EEPROMwrite(CARDIOGRAM_PAUSE_ADDR, ECG_PAUSE_DEFAULT + 1);
    savePanelEffectFlags((panelEffectFlags() & ~ECG_GRID_RGB) | ECG_DEFAULT_FLAGS);
  }
  if (effect == MC_BALL) {
    EEPROMwrite(CUBE_COLOR_MODE_ADDR, 0);
    EEPROMwrite(CUBE_COLOR_ADDR, 0);
  }
  if (effect == MC_FIRE) EEPROMwrite(FIRE_COLOR_ADDR, 0);
  if (effect == MC_STARS) EEPROMwrite(STARS_COLOR_ADDR, 0);
  if (effect == MC_STARS2) EEPROMwrite(CURTAIN_COLOR_ADDR, 0);
  if (effect == MC_RUBIK) EEPROMwrite(RUBIK_AREA_ADDR, 0);
  set_EffectSpeed(effect, defaultEffectSpeed(effect));
  set_EffectContrast(effect, defaultEffectContrast(effect));
  if (effect != MC_CLOCK) set_EffectScaleParam(effect, defaultEffectDensity(effect));
  set_EffectScaleParam2(effect, defaultEffectStyle(effect));
}

static void panelRestart() {
  saveSettings();
  panelHttp.send(202, "application/json", "{\"restarting\":true}");
  schedulePanelRestart();
}

static void effectSyncStatus() {
  DynamicJsonDocument doc(640);
  const IPAddress source = effectSyncSource();
  doc["automatic"] = effectSyncAutomatic();
  doc["pending"] = effectSyncWaiting();
  doc["source"] = source == IPAddress(0, 0, 0, 0) ? String() : source.toString();
  JsonArray peers = doc["peers"].to<JsonArray>();
  for (uint8_t index = 0; index < EFFECT_SYNC_PEERS; ++index) {
    JsonObject peer = peers.createNestedObject();
    const IPAddress address = effectSyncTarget(index);
    peer["ip"] = address == IPAddress(0, 0, 0, 0) ? String() : address.toString();
    peer["confirmed"] = effectSyncTargetConfirmed(index);
  }
  panelJson(doc);
}

static bool effectSyncParseAddress(const String &value, IPAddress &address) {
  address = IPAddress(0, 0, 0, 0);
  return !value.length() || (address.fromString(value.c_str()) &&
    address[0] != 0 && address[0] != 127 && address[0] < 224 && address != WiFi.localIP());
}

static void saveEffectSyncConfiguration() {
  const int automatic = panelNumber("automatic", 1);
  IPAddress source, targets[EFFECT_SYNC_PEERS];
  const IPAddress empty(0, 0, 0, 0);
  bool valid = automatic >= 0 && effectSyncParseAddress(panelHttp.arg("source"), source);
  for (uint8_t index = 0; valid && index < EFFECT_SYNC_PEERS; ++index) {
    const String name = "peer" + String(index);
    valid = effectSyncParseAddress(panelHttp.arg(name), targets[index]);
    if (targets[index] == empty) continue;
    if (source != empty || wallIsFollower(panelWallRole())) valid = false;
    for (uint8_t prev = 0; prev < index; ++prev) if (targets[index] == targets[prev]) valid = false;
  }
  if (!valid || (source != empty && wallIsLeader(panelWallRole()))) {
    panelError(400, "Проверьте IP, дубликаты и роль панели");
    return;
  }
  configureEffectSync(automatic, source, targets);
  panelRestart();
}

static void panelWallStatus() {
  StaticJsonDocument<256> doc;
  doc["role"] = panelWallRole();
  doc["peer"] = panelWallPeer().toString();
  doc["peerWidth"] = panelWallPeerWidth();
  doc["confirmed"] = panelWallPeerConfirmed();
  doc["mode"] = panelWallReportedKind();
  panelJson(doc);
}

static void panelSaveWall() {
  const int role = panelNumber("role", WALL_FOLLOWER_LEFT);
  const int width = panelNumber("peerWidth", WALL_MAX_WIDTH);
  IPAddress peer(0, 0, 0, 0);
  const String peerText = panelHttp.arg("peer");
  if (role < 0 || (role > WALL_OFF &&
      (!peer.fromString(peerText.c_str()) || peer[0] == 0 || peer[0] == 127 || peer[0] >= 224 ||
       peer == WiFi.localIP() || pWIDTH < 4 || pWIDTH > WALL_MAX_WIDTH ||
       pHEIGHT < 4 || pHEIGHT > WALL_MAX_WIDTH || NUM_LEDS > WALL_MAX_PIXELS ||
       (wallIsLeader(role) && (width < 4 || width * pHEIGHT > WALL_MAX_PIXELS))))) {
    panelError(400, "Проверьте IP и размер панелей");
    return;
  }
  configurePanelWall(role, wallIsLeader(role) ? width : 0, peer);
  panelRestart();
}

static void panelNetwork() {
  StaticJsonDocument<512> doc;
  doc["ssid"] = ssid;
  doc["hasPassword"] = pass.length() != 0;
  const IPAddress ip(IP_STA[0], IP_STA[1], IP_STA[2], IP_STA[3]);
  doc["ip"] = ip == IPAddress(0, 0, 0, 0) ? String() : ip.toString();
  doc["hostname"] = host_name;
  doc["apName"] = apName;
  doc["keepAp"] = useSoftAP;
  doc["routerIp"] = wifi_connected ? WiFi.localIP().toString() : String();
  panelJson(doc);
}

static bool panelAccessPointValid() {
  const String name = panelHttp.arg("apName"), password = panelHttp.arg("apPassword");
  return name.length() && name.length() <= 10 && panelNumber("keepAp", 1) >= 0 &&
         (!password.length() || (password.length() >= 8 && password.length() <= 16));
}

static void panelApplyAccessPoint() {
  set_SoftAPName(panelHttp.arg("apName"));
  const String password = panelHttp.arg("apPassword");
  if (password.length()) set_SoftAPPass(password);
  putUseSoftAP(panelNumber("keepAp", 1) == 1);
}

static void panelSaveNetwork(bool combined) {
  const String name = panelHttp.arg("ssid"), password = panelHttp.arg("password");
  const int security = panelNumber("openNetwork", 1);
  const bool open = security == 1;
  IPAddress address(0, 0, 0, 0);
  const String ip = panelHttp.arg("ip");
  const String hostname = panelHttp.hasArg("hostname") ? panelHttp.arg("hostname") : host_name;
  const bool validAddress = (!ip.length() || address.fromString(ip.c_str())) &&
    (address == IPAddress(0, 0, 0, 0) || address[0] == 10 ||
     (address[0] == 172 && address[1] >= 16 && address[1] <= 31) ||
     (address[0] == 192 && address[1] == 168));
  if (!name.length() || name.length() > 32 || security < 0 || !validAddress || !validPanelHostname(hostname) ||
      (password.length() && (password.length() < 8 || password.length() > 63)) ||
      (combined && !panelAccessPointValid())) {
    panelError(400, "Недопустимое имя сети, пароль или IP");
    return;
  }
  const String nextPassword = open ? String() : (password.length() ? password : pass);
  if (!open && nextPassword.length() < 8) {
    panelError(400, "Введите пароль роутера или выберите открытую сеть");
    return;
  }
  const bool ssidChanged = name != ssid;
  if (ssidChanged && !putSsid(name)) {
    putSsid(ssid);
    panelError(500, "Ошибка сохранения имени сети");
    return;
  }
  if (nextPassword != pass && !putPass(nextPassword)) {
    putPass(pass);
    if (ssidChanged) putSsid(ssid);
    panelError(500, "Ошибка сохранения пароля");
    return;
  }
  if (getSsid() != name || getPass() != nextPassword) {
    if (ssidChanged) putSsid(ssid);
    if (nextPassword != pass) putPass(pass);
    DEBUGLN(F("[WiFi] LittleFS credentials readback mismatch"));
    panelError(500, "LittleFS вернула другие данные Wi-Fi");
    return;
  }
  DEBUGLN(F("[WiFi] LittleFS credentials verified"));
  ssid = name;
  pass = nextPassword;
  EEPROM_string_write(PANEL_HOST_ADDR, hostname, PANEL_HOST_MAX);
  set_StaticIP(address[0], address[1], address[2], address[3]);
  if (combined) panelApplyAccessPoint();
  panelRestart();
}

static bool panelInteger(const String &input, long &value) {
  if (!input.length() || input.length() > 11) return false;
  char *end;
  errno = 0;
  value = strtol(input.c_str(), &end, 10);
  return errno == 0 && end != input.c_str() && *end == '\0';
}

static void panelRefreshTime() {
  if (manualNtpResult == ManualNtpResult::Pending) manualNtpResult = ManualNtpResult::Cancelled;
  ntpSyncTimer.setInterval(60000UL * SYNC_TIME_PERIOD);
  refresh_time = true;
  getNtpInProgress = false;
  allowNtpCorrection = true;
  ntp_t = 0;
  ntp_cnt = 0;
}

static void panelTimeSyncStatus() {
  if (manualNtpResult == ManualNtpResult::Pending && (!useNtp || !wifi_connected)) {
    manualNtpResult = ManualNtpResult::Cancelled;
  }
  StaticJsonDocument<160> doc;
  switch (manualNtpResult) {
    case ManualNtpResult::Pending: doc["status"] = F("pending"); break;
    case ManualNtpResult::Success:
      doc["status"] = F("success");
      doc["time"] = getDateTimeString(manualNtpTime);
      break;
    case ManualNtpResult::DnsError: doc["status"] = F("dns"); break;
    case ManualNtpResult::Timeout: doc["status"] = F("timeout"); break;
    case ManualNtpResult::Rejected: doc["status"] = F("rejected"); break;
    case ManualNtpResult::Cancelled: doc["status"] = F("cancelled"); break;
    default: doc["status"] = F("idle"); break;
  }
  panelJson(doc);
}

static bool panelNtpNameValid(const String &name) {
  if (!name.length() || name.length() >= sizeof(ntpServerName)) return false;
  bool first = true;
  char previous = 0;
  for (size_t i = 0; i < name.length(); ++i) {
    const char c = name[i];
    const bool alphanumeric = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (!alphanumeric && (first || (c != '-' && c != '.'))) return false;
    if (c == '.' && previous == '-') return false;
    first = c == '.';
    previous = c;
  }
  return !first && previous != '-';
}

#if USE_WEATHER == 1
static void panelRefreshWeather(bool invalidate) {
  if (invalidate) init_weather = false;
  weatherTimer.setInterval(60000UL * SYNC_WEATHER_PERIOD);
  weather_t = 0;
  weather_cnt = 0;
  weatherRequestStatus = 0;
  refresh_weather = useWeather > 0;
  if (thisMode == MC_WEATHER) loadingFlag = true;
}

static void panelWeather() {
  StaticJsonDocument<512> doc;
  doc["provider"] = useWeather;
  doc["period"] = SYNC_WEATHER_PERIOD;
  doc["yandexRegion"] = regionID;
  doc["openWeatherCity"] = regionID2;
  doc["showInClock"] = showWeatherInClock;
  doc["dayColor"] = useTemperatureColor;
  doc["nightColor"] = useTemperatureColorNight;
  doc["hasCustomKey"] = LittleFS.exists("/weather.key");
  doc["online"] = wifi_connected;
  doc["timeReady"] = init_time;
  doc["status"] = weatherRequestStatus;
  if (init_weather) {
    doc["temperature"] = temperature;
    doc["description"] = weather;
    doc["ageSeconds"] = (millis() - weather_time) / 1000;
  }
  panelJson(doc);
}

static void panelSaveWeather() {
  const int provider = panelNumber("provider", 2), period = panelNumber("period", 255);
  const int showInClock = panelNumber("showInClock", 1), dayColor = panelNumber("dayColor", 1);
  const int nightColor = panelNumber("nightColor", 1), resetKey = panelNumber("resetKey", 1);
  long yandex, openWeather;
  const String key = panelHttp.arg("key");
  if (provider < 0 || period < 1 || showInClock < 0 || dayColor < 0 || nightColor < 0 || resetKey < 0 ||
      !panelInteger(panelHttp.arg("yandexRegion"), yandex) || yandex < 0 ||
      !panelInteger(panelHttp.arg("openWeatherCity"), openWeather) || openWeather < 0 ||
      (provider == 1 && yandex == 0) || (provider == 2 && openWeather == 0) ||
      (key.length() && (!validWeatherKey(key) || resetKey))) {
    panelError(400, "Проверьте код города, интервал или ключ OpenWeatherMap.");
    return;
  }
  if ((key.length() || resetKey) && !saveWeatherKey(key)) {
    panelError(500, "Ошибка сохранения ключа погоды.");
    return;
  }
  const bool invalidate = useWeather != provider || regionID != uint32_t(yandex) ||
                          regionID2 != uint32_t(openWeather) || key.length() || resetKey;
  set_useWeather(provider);
  set_SYNC_WEATHER_PERIOD(period);
  set_regionID(yandex);
  set_regionID2(openWeather);
  set_showWeatherInClock(showInClock);
  set_useTemperatureColor(dayColor);
  set_useTemperatureColorNight(nightColor);
  panelRefreshWeather(invalidate);
  saveSettings();
  panelWeather();
}
#endif

static void panelPreferences() {
  DynamicJsonDocument doc(3072);
#define PANEL_READ(key, current, write, low, high) doc[key] = current;
  PANEL_PREFERENCES(PANEL_READ)
#undef PANEL_READ
  doc["scheduleSlots"] = WEB_SCHEDULE_SLOTS;
  for (uint8_t i = 0; i < EXTRA_SCHEDULE_SLOTS; ++i) {
    const String key = "schedule" + String(5 + i);
    doc[key + "Hour"] = extraSchedule[i].hour;
    doc[key + "Minute"] = extraSchedule[i].minute;
    doc[key + "Effect"] = extraSchedule[i].effect;
  }
  doc["ntpServer"] = ntpServerName;
  doc["ntpDefault"] = F(DEFAULT_NTP_SERVER);
  JsonArray times = doc["alarmTimes"].to<JsonArray>();
  for (int day = 0; day < 7; ++day) times.add(60 * alarmHour[day] + alarmMinute[day]);
#if USE_MQTT == 1
  doc["mqttEnabled"] = useMQTT;
  doc["mqttServer"] = mqtt_server;
  doc["mqttUser"] = mqtt_user;
  doc["mqttPort"] = mqtt_port;
  doc["mqttPrefix"] = mqtt_prefix;
#endif
  panelJson(doc);
}

static bool panelSavePreference() {
  const String field = panelHttp.arg("field"), input = panelHttp.arg("value");
  long value;
  if (field == "ntpServer") {
    if (input.length() && !panelNtpNameValid(input)) return false;
    set_ntpServerName(input.length() ? input : String(F(DEFAULT_NTP_SERVER)));
    panelRefreshTime();
    return true;
  }
#if USE_MQTT == 1
  if (field == "mqttServer" && input.length() < sizeof(mqtt_server)) { set_MqttServer(input); return true; }
  if (field == "mqttUser" && input.length() < sizeof(mqtt_user)) { set_MqttUser(input); return true; }
  if (field == "mqttPassword" && input.length() < sizeof(mqtt_pass)) { set_MqttPass(input); return true; }
  if (field == "mqttPrefix" && input.length() < sizeof(mqtt_prefix)) { set_MqttPrefix(input); return true; }
#endif
  if (!panelInteger(input, value)) return false;
  if (field == "alarmTime") {
    const int day = panelNumber("day", 7);
    if (day < 1 || value < 0 || value >= 1440) return false;
    set_alarmTime(day, value / 60, value % 60);
    calculateDawnTime();
    return true;
  }
#if USE_MQTT == 1
  if (field == "mqttEnabled" && value >= 0 && value <= 1) { set_useMQTT(value); return true; }
  if (field == "mqttPort" && value > 0 && value <= 32767) { set_mqtt_port(value); return true; }
#endif
#define PANEL_WRITE(key, current, write, low, high) \
  if (field == key) { if (value < (low) || value > (high)) return false; write; return true; }
  PANEL_PREFERENCES(PANEL_WRITE)
#undef PANEL_WRITE
  return false;
}

// The four preference forms submit a whole block. Validate before applying any field.
static bool panelSavePreferenceBlock(bool &restart) {
  bool any = false;
#define CHECK_BLOCK(key, current, write, low, high) \
  if (panelHttp.hasArg(key)) { \
    long value; \
    if (!panelInteger(panelHttp.arg(key), value) || value < (low) || value > (high)) return false; \
    any = true; \
  }
  PANEL_GENERAL_SETTINGS(CHECK_BLOCK)
  PANEL_CLOCK_SETTINGS(CHECK_BLOCK)
  PANEL_TEXT_SETTINGS(CHECK_BLOCK)
  PANEL_SYNC_SETTINGS(CHECK_BLOCK)
#undef CHECK_BLOCK
  if (!any) return false;
#define APPLY_BLOCK(key, current, write, low, high) \
  if (panelHttp.hasArg(key)) { const long value = panelHttp.arg(key).toInt(); write; }
  PANEL_GENERAL_SETTINGS(APPLY_BLOCK)
  PANEL_CLOCK_SETTINGS(APPLY_BLOCK)
  PANEL_TEXT_SETTINGS(APPLY_BLOCK)
  PANEL_SYNC_SETTINGS(APPLY_BLOCK)
#undef APPLY_BLOCK
  restart = panelHttp.hasArg("syncMode") || panelHttp.hasArg("syncData") || panelHttp.hasArg("syncGroup");
  checkClockOrigin();
  setTimersForMode(thisMode);
  if (isNightClock && panelHttp.hasArg("nightBrightness")) {
    set_specialBrightness(nightClockBrightness);
    FastLED.setBrightness(specialBrightness);
  }
  return true;
}

static bool panelScheduleEffect(const String &key, long &value) {
  return panelInteger(panelHttp.arg(key), value) && value >= -3 && value <= MAX_EFFECT &&
         (value <= 0 || !removedEffect(value - 1));
}

static int panelSaveSchedule() {
  long sunrise, sunset;
  ScheduleSlot slots[WEB_SCHEDULE_SLOTS];
  if (!panelScheduleEffect("sunriseEffect", sunrise) || !panelScheduleEffect("sunsetEffect", sunset)) return 400;
  for (uint8_t i = 0; i < WEB_SCHEDULE_SLOTS; ++i) {
    const String key = "schedule" + String(i + 1);
    long time, effect;
    if (!panelInteger(panelHttp.arg(key + "Time"), time) || time < 0 || time >= 1440 ||
        !panelScheduleEffect(key + "Effect", effect)) return 400;
    slots[i] = {uint8_t(time / 60), uint8_t(time % 60), int16_t(effect)};
  }
  if (!saveExtraSchedule(slots + 4)) return 500;
  set_dawn_effect_id(sunrise);
  set_dusk_effect_id(sunset);
#define PANEL_APPLY_SLOT(n) \
  set_AM##n##_hour(slots[n - 1].hour); \
  set_AM##n##_minute(slots[n - 1].minute); \
  set_AM##n##_effect_id(slots[n - 1].effect);
  PANEL_APPLY_SLOT(1)
  PANEL_APPLY_SLOT(2)
  PANEL_APPLY_SLOT(3)
  PANEL_APPLY_SLOT(4)
#undef PANEL_APPLY_SLOT
  return commitPanelSettings() ? 200 : 500;
}

static bool panelSaveAlarm() {
  const int days = panelNumber("alarmDays", 127);
  const int dawn = panelNumber("dawnDuration", 59);
  const int duration = panelNumber("alarmDuration", 10);
  const int effect = panelNumber("alarmEffect", MAX_EFFECT - 1);
  if (days < 0 || dawn < 1 || duration < 1 || effect < 0 || removedEffect(effect)) return false;
  int times[7];
  for (uint8_t i = 0; i < 7; ++i) {
    long time;
    if (!panelInteger(panelHttp.arg("alarmTime" + String(i + 1)), time) || time < 0 || time >= 1440) return false;
    times[i] = time;
  }
  set_alarmWeekDay(days);
  set_dawnDuration(dawn);
  set_alarmDuration(duration);
  set_alarmEffect(effect);
  for (uint8_t i = 0; i < 7; ++i) set_alarmTime(i + 1, times[i] / 60, times[i] % 60);
  calculateDawnTime();
  return true;
}

static void panelReadText() {
  if (!panelHttp.hasArg("index")) {
    StaticJsonDocument<JSON_OBJECT_SIZE(4) + JSON_ARRAY_SIZE(STANDALONE_TEXT_LINES)> doc;
    doc["limit"] = STANDALONE_TEXT_LENGTH;
    doc["autoplay"] = standaloneTextAutoplay();
    doc["source"] = standaloneTextSource();
    JsonArray lines = doc.createNestedArray("lines");
    for (uint8_t i = 0; i < STANDALONE_TEXT_LINES; ++i) lines.add(textLines[i].c_str());
    panelJson(doc);
    return;
  }
  const int index = panelNumber("index", 35);
  if (index < 0) { panelError(400, "Недопустимый номер строки"); return; }
  DynamicJsonDocument doc(JSON_OBJECT_SIZE(1) + textLines[index].length() + 1);
  doc["text"] = textLines[index];
  panelJson(doc);
}

static bool panelSaveText() {
  const int index = panelNumber("index", 35);
  if (index < 0 || !panelHttp.hasArg("text")) return false;
  const String input = panelHttp.arg("text");
  if (input.indexOf('\r') >= 0 || input.indexOf('\n') >= 0 ||
      (index < STANDALONE_TEXT_LINES && standaloneTextBytes(input) < input.length())) return false;
  const String previous = textLines[index];
  textLines[index] = index == 0 && input == "#" ? "##" : input;
  size_t used = 1;
  for (const String &line : textLines) used += line.length() + 1;
  if (used >= EEPROM_MAX - TEXT_EEPROM) {
    textLines[index] = previous;
    return false;
  }
  saveTexts();
  rescanTextEvents();
  addKeyToChanged("TY");
  return true;
}

static void panelGameDemo() {
  StaticJsonDocument<64> doc;
  uint8_t mask = 0;
  for (uint8_t index = 0; index < sizeof(PANEL_GAME_MODES); ++index) {
    if (getEffectUsage(PANEL_GAME_MODES[index])) mask |= 1 << index;
  }
  doc["mask"] = mask;
  panelJson(doc);
}

static void panelWrite() {
  // A cross-origin browser request cannot add this header without a CORS grant.
  if (panelHttp.header("X-Panel-Control") != "1") {
    panelError(403, "Missing control header");
    return;
  }
  if (panelFirmwareBusy()) {
    panelError(503, "Идёт запись прошивки");
    return;
  }
  if (panelRestartPending) {
    panelError(503, "Restart scheduled");
    return;
  }

  const String action = panelHttp.arg("action");
  const int effect = panelNumber("id", MAX_EFFECT - 1);
  if ((action == "select" || action == "effect" || action == "reset") && removedEffect(effect)) {
    panelError(404, "Эффект удалён");
    return;
  }
  if (action == "wiringTest" || action == "stopWiringTest") {
    if (action == "wiringTest") startPanelWiringTest();
    else stopPanelWiringTest();
    panelHttp.send(200, "application/json", "{}");
    return;
  }
  stopPanelWiringTest();
  if (action == "effectSyncConfig") {
    saveEffectSyncConfiguration();
    return;
  } else if (action == "effectSyncNow") {
    bool hasPeer = false;
    for (uint8_t index = 0; index < EFFECT_SYNC_PEERS; ++index) {
      hasPeer |= effectSyncTarget(index) != IPAddress(0, 0, 0, 0);
    }
    if (!hasPeer || effectSyncSource() != IPAddress(0, 0, 0, 0)) {
      panelError(409, "Укажите ведомые панели на ведущей");
      return;
    }
    requestEffectSync();
    effectSyncStatus();
    return;
  } else if (action == "wall") {
    panelSaveWall();
    return;
  } else if (action == "network" || action == "wifi") {
    panelSaveNetwork(action == "network");
    return;
  } else if (action == "accessPoint") {
    if (!panelAccessPointValid()) {
      panelError(400, "Проверьте имя и пароль точки доступа.");
      return;
    }
    panelApplyAccessPoint();
    panelRestart();
    return;
  } else if (action == "timeSettings") {
    const int enabled = panelNumber("ntp", 1), period = panelNumber("period", 255);
    const String server = panelHttp.arg("server");
    long timezone;
    if (enabled < 0 || period < 1 || (server.length() && !panelNtpNameValid(server)) ||
        !panelInteger(panelHttp.arg("timezone"), timezone) || timezone < -12 || timezone > 14) {
      panelError(400, "Проверьте NTP-сервер, интервал и часовой пояс.");
      return;
    }
    set_useNtp(enabled);
    set_ntpServerName(server.length() ? server : String(F(DEFAULT_NTP_SERVER)));
    set_SYNC_TIME_PERIOD(period);
    set_timeZoneOffset(timezone);
    panelRefreshTime();
    calculateDawnTime();
    saveSettings();
    panelPreferences();
    return;
  } else if (action == "ntpRefresh") {
    if (!useNtp || !wifi_connected) {
      panelError(409, "Включите автоматическую синхронизацию и подключите панель к роутеру.");
      return;
    }
    if (debug_hours >= 0 && debug_mins >= 0) {
      panelError(409, "Выключите отладку часов.");
      return;
    }
    if (manualNtpResult != ManualNtpResult::Pending) {
      panelRefreshTime();
      manualNtpResult = ManualNtpResult::Pending;
    }
    panelHttp.send(202, "application/json", "{}");
    return;
#if USE_WEATHER == 1
  } else if (action == "weatherSettings") {
    panelSaveWeather();
    return;
  } else if (action == "weatherRefresh") {
    if (!useWeather || !wifi_connected || !init_time) {
      panelError(409, "Выберите сервис погоды, подключите панель к роутеру и установите время.");
      return;
    }
    if (debug_hours >= 0 && debug_mins >= 0) {
      panelError(409, "Выключите отладку часов.");
      return;
    }
    panelRefreshWeather(false);
    panelHttp.send(202, "application/json", "{}");
    return;
#endif
  } else if (action == "preferenceBlock") {
    bool restart = false;
    if (!panelSavePreferenceBlock(restart)) {
      panelError(400, "Недопустимое значение настройки");
    } else if (!commitPanelSettings()) {
      panelError(500, "Не удалось сохранить настройки");
    } else if (restart) {
      panelRestart();
    } else {
      panelHttp.send(200, "application/json", "{}");
    }
    return;
  } else if (action == "preference") {
    if (!panelSavePreference()) {
      panelError(400, "Недопустимое значение настройки");
      return;
    }
    const String field = panelHttp.arg("field");
    if (field.startsWith("sync") || field.startsWith("mqtt")) {
      panelRestart();
    } else {
      if (field == "clockOrientation" || field == "clockSize") checkClockOrigin();
      if (field == "clockSpeed" || field == "textSpeed") setTimersForMode(thisMode);
      if (field == "ntp" || field == "timezone" || field == "ntpPeriod") {
        panelRefreshTime();
      }
#if USE_WEATHER == 1
      if (field == "weather" || field == "weatherRegion" || field == "weatherRegion2" || field == "weatherPeriod") {
        panelRefreshWeather(field != "weatherPeriod");
      }
#endif
      if (field == "nightBrightness" && isNightClock) {
        set_specialBrightness(nightClockBrightness);
        FastLED.setBrightness(specialBrightness);
      }
      calculateDawnTime();
      saveSettings();
      panelPreferences();
    }
    return;
  } else if (action == "time") {
    const int year = panelNumber("year", 2099), month = panelNumber("month", 12);
    const int day = panelNumber("day", 31), hour = panelNumber("hour", 23);
    const int minute = panelNumber("minute", 59);
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year < 2020 || month < 1 || day < 1 || hour < 0 || minute < 0 ||
        day > days[month - 1] + (month == 2 && year % 4 == 0)) {
      panelError(400, "Недопустимая дата или время");
      return;
    }
    setCurrentTime(hour, minute, 0, day, month, year);
    panelHttp.send(200, "application/json", "{}");
    return;
  } else if (action == "schedule" || action == "alarm") {
    const int status = action == "schedule" ? panelSaveSchedule() :
                       !panelSaveAlarm() ? 400 : commitPanelSettings() ? 200 : 500;
    if (status != 200) {
      panelError(status, status == 400 ? "Проверьте время и настройки" : "Не удалось сохранить настройки");
      return;
    }
    panelHttp.send(200, "application/json", "{}");
    return;
  } else if (action == "stopAlarm") {
    stopAlarm();
    panelHttp.send(200, "application/json", "{}");
    return;
  } else if (action == "textSettings") {
    const bool hasAutoplay = panelHttp.hasArg("autoplay"), hasSource = panelHttp.hasArg("source");
    const int enabled = hasAutoplay ? panelNumber("autoplay", 1) : standaloneTextAutoplay();
    const int source = hasSource ? panelNumber("source", STANDALONE_TEXT_LINES) : standaloneTextSource();
    if ((!hasAutoplay && !hasSource) || enabled < 0 || source < 0) {
      panelError(400, "Недопустимые настройки бегущей строки");
      return;
    }
    saveStandaloneTextConfig(enabled, source);
    saveSettings();
    StaticJsonDocument<JSON_OBJECT_SIZE(2)> doc;
    doc["autoplay"] = bool(enabled);
    doc["source"] = source;
    panelJson(doc);
    return;
  } else if (action == "scrollText") {
    String input = panelHttp.arg("text");
    input.trim();
    const int8_t source = panelHttp.arg("configured") == "1" ? standaloneTextSource() :
                          panelHttp.arg("random") == "1" ? STANDALONE_TEXT_LINES : -1;
    if (source < 0 && (!input.length() || standaloneTextBytes(input) != input.length())) {
      panelError(400, "Введите от 1 до 48 символов");
      return;
    }
    if (!startStandaloneText(input, source)) {
      panelError(400, "Нет строк с текстом для показа");
      return;
    }
    setManualModeTo(true);
  } else if (action == "previewText") {
    const String input = panelHttp.arg("text");
    if (!input.length() || input.length() > 512) { panelError(400, "Введите до 512 байт текста"); return; }
    setImmediateText(input);
    panelHttp.send(200, "application/json", "{}");
    return;
  } else if (action == "text") {
    if (!panelSaveText()) {
      panelError(400, "Недопустимая строка или недостаточно места");
      return;
    }
    saveSettings();
    panelHttp.send(200, "application/json", "{}");
    return;
  } else if (action == "gpio" || action == "pins") {
    PanelPinConfig config = panelPinConfig();
    bool valid;
    if (action == "gpio") {
      config.data[0] = panelNumber("gpio", 39);
      valid = checkPanelPins(config);
    } else {
      valid = panelPinArguments(config);
    }
    if (!valid) {
      panelError(400, "Проверьте назначение GPIO: выводы должны быть доступны и не повторяться, а число DATA должно соответствовать геометрии.");
      return;
    }
    savePanelPins(config);
    panelRestart();
    return;
  } else if (action == "select" && effect >= 0) {
    set_isTurnedOff(false);
    setManualModeTo(true);
    setEffect(effect);
    DEBUG(F("[HTTP] effect="));
    DEBUG(thisMode);
    DEBUG(F(", heap="));
    DEBUGLN(ESP.getFreeHeap());
  } else if ((action == "effect" || action == "reset") && effect >= 0) {
    if (action == "reset") {
      if (effect == MC_GREEN_RADAR && !saveRadarSettings(defaultRadarSettings)) {
        panelError(500, "Не удалось сохранить настройки радара");
        return;
      }
      resetPanelEffect(effect);
    } else {
      const int speed = panelNumber("speed", 255), contrast = panelNumber("contrast", 255);
      const int density = panelNumber("density", 255), style = panelNumber("style", 255);
      if (speed < 0 || contrast < 10 || density < 0 || style < 0 ||
          ((effect == MC_MATRIX_SPIRAL_ORBITS || effect == MC_MATRIX_CARDIOGRAM) && style > 2)) {
        panelError(400, "Invalid effect settings");
        return;
      }
      const int fireworksLimit = panelNumber("fireworksLimit", 4);
      if ((panelHttp.hasArg("fireworksLimit") && (effect != MC_FIREWORKS_VOLLEY || fireworksLimit < 3)) ||
          (effect == MC_FIREWORKS_VOLLEY &&
           (density < FIREWORKS_MIN_TENTHS || style > FIREWORKS_MAX_TENTHS || density > style))) {
        panelError(400, "Недопустимый диапазон паузы или число ракет");
        return;
      }
      long clockColor = -1;
      if (panelHttp.hasArg("clockColor") && (effect != MC_CLOCK ||
          !panelInteger(panelHttp.arg("clockColor"), clockColor) || clockColor < 0 || clockColor > 0xFFFFFF)) {
        panelError(400, "Недопустимый цвет часов");
        return;
      }
      const int clockMode = panelNumber("clockEffectMode", CLOCK_EFFECT_MODE_MAX);
      if (panelHttp.hasArg("clockEffectMode") && (effect != MC_CLOCK || clockMode < 0)) {
        panelError(400, "Недопустимый режим цвета часов");
        return;
      }
      long clockSymbols[5] = {-1, -1, -1, -1, -1};
      if (effect == MC_CLOCK) {
        char key[] = "clockSymbol0";
        for (uint8_t i = 0; i < 5; ++i) {
          key[11] = '0' + i;
          if (panelHttp.hasArg(key) && (!panelInteger(panelHttp.arg(key), clockSymbols[i]) ||
              clockSymbols[i] < 0 || clockSymbols[i] > 0xFFFFFF)) {
            panelError(400, "Недопустимый цвет символа часов");
            return;
          }
        }
      }
      long lampColor = -1;
      if (panelHttp.hasArg("lampColor") && (effect != MC_FILL_COLOR ||
          !panelInteger(panelHttp.arg("lampColor"), lampColor) || lampColor < 0 || lampColor > 0xFFFFFF)) {
        panelError(400, "Недопустимый цвет лампы");
        return;
      }
      struct ExtraColorField { const char *name; uint8_t effect; uint8_t kind; };
      const ExtraColorField extraColors[] = {{"trainColor", MC_TRAIN, TRAIN_RGB},
        {"ecgGridColor", MC_CARDIOGRAM_SWEEP, ECG_GRID_RGB}};
      long colors[sizeof(extraColors) / sizeof(extraColors[0])] = {-1, -1};
      for (uint8_t i = 0; i < sizeof(colors) / sizeof(colors[0]); ++i) {
        const auto &field = extraColors[i];
        if (panelHttp.hasArg(field.name) && (effect != field.effect ||
            !panelInteger(panelHttp.arg(field.name), colors[i]) || colors[i] < 0 || colors[i] > 0xFFFFFF)) {
          panelError(400, "Недопустимый цвет эффекта");
          return;
        }
      }
      const int pinwheelAuto = panelNumber("pinwheelAuto", 1);
      const int ribbonOrientation = panelNumber("ribbonOrientation", 2);
      const int ribbonMovement = panelNumber("ribbonMovement", 2);
      if ((panelHttp.hasArg("pinwheelAuto") && (effect != MC_COLOR_PINWHEEL || pinwheelAuto < 0)) ||
          (panelHttp.hasArg("ribbonOrientation") && (effect != MC_RAINBOW_RIBBON || ribbonOrientation < 0)) ||
          (panelHttp.hasArg("ribbonMovement") && (effect != MC_RAINBOW_RIBBON || ribbonMovement < 0))) {
        panelError(400, "Недопустимый режим движения");
        return;
      }
      const int aircraftDirection = panelNumber("aircraftDirection", AIRCRAFT_AUTO);
      if (panelHttp.hasArg("aircraftDirection") && (effect != MC_AIRPLANE || aircraftDirection < 0 || (aircraftDirection >= 4 && aircraftDirection != AIRCRAFT_AUTO))) {
        panelError(400, "Недопустимое направление самолёта");
        return;
      }
      const int gridEnabled = panelNumber("ecgGrid", 1), ecgRandom = panelNumber("ecgRandom", 1);
      if ((panelHttp.hasArg("ecgGrid") && (effect != MC_CARDIOGRAM_SWEEP || gridEnabled < 0)) ||
          (panelHttp.hasArg("ecgRandom") && (effect != MC_CARDIOGRAM_SWEEP || ecgRandom < 0))) {
        panelError(400, "Недопустимый режим эффекта");
        return;
      }
      const int cubeMode = panelNumber("cubeColorMode", 1);
      const int rubikArea = panelNumber("rubikArea", 100);
      long cubeColor = -1, fireColor = -1, starsColor = -1, curtainColor = -1;
      if ((panelHttp.hasArg("starsColor") && (effect != MC_STARS ||
            !panelInteger(panelHttp.arg("starsColor"), starsColor) || starsColor < 0 || starsColor > 0xFFFFFF)) ||
          (panelHttp.hasArg("curtainColor") && (effect != MC_STARS2 ||
            !panelInteger(panelHttp.arg("curtainColor"), curtainColor) || curtainColor < 0 || curtainColor > 0xFFFFFF))) {
        panelError(400, "Недопустимый цвет эффекта");
        return;
      }
      if ((panelHttp.hasArg("cubeColorMode") && (effect != MC_BALL || cubeMode < 0)) ||
          (panelHttp.hasArg("rubikArea") && (effect != MC_RUBIK || rubikArea < 0)) ||
          (panelHttp.hasArg("cubeColor") && (effect != MC_BALL ||
            !panelInteger(panelHttp.arg("cubeColor"), cubeColor) || cubeColor < 0 || cubeColor > 0xFFFFFF)) ||
          (panelHttp.hasArg("fireColor") && (effect != MC_FIRE ||
            !panelInteger(panelHttp.arg("fireColor"), fireColor) || fireColor < 0 || fireColor > 0xFFFFFF))) {
        panelError(400, "Недопустимый параметр эффекта");
        return;
      }
      const int lampAutoColor = panelNumber("lampAutoColor", 1);
      const int lampSpeed = panelNumber("lampColorSpeed", 100);
      if ((panelHttp.hasArg("lampAutoColor") && (effect != MC_FILL_COLOR || lampAutoColor < 0)) ||
          (panelHttp.hasArg("lampColorSpeed") && (effect != MC_FILL_COLOR || lampSpeed < 0))) {
        panelError(400, "Недопустимая настройка автосмены цвета лампы");
        return;
      }
      const int pause = panelNumber("pause", 30);
      if (panelHttp.hasArg("pause") && ((effect != MC_CARDIOGRAM_SWEEP && effect != MC_CARDIOGRAM_LEGACY) || pause < 0)) {
        panelError(400, "Недопустимая пауза");
        return;
      }
      const int wall = panelNumber("wall", 1);
      if (panelHttp.hasArg("wall") && (!panelWallEffectSupported(effect) || wall < 0)) {
        panelError(400, "Эффект не поддерживает выбранный режим полотна");
        return;
      }
      const int use = panelNumber("autoplay", 1);
      const int textOverlay = panelNumber("textOverlay", 1);
      const int clockOverlay = panelNumber("clockOverlay", 1);
      if ((panelHttp.hasArg("autoplay") && use < 0) ||
          (panelHttp.hasArg("textOverlay") && textOverlay < 0) ||
          (panelHttp.hasArg("clockOverlay") && clockOverlay < 0)) {
        panelError(400, "Invalid effect flags");
        return;
      }
      if (clockColor >= 0) {
        set_globalClockColor(clockColor);
        set_COLOR_MODE(3);
      }
      if (clockMode >= 0) {
        if (effect == thisMode && clockMode == 1 && clockEffectColorMode() != 1) loadingFlag = true;
        EEPROMwrite(CLOCK_EFFECT_MODE_ADDR, clockMode);
      }
      if (effect == MC_GREEN_RADAR) {
        uint8_t options[sizeof(radarSettings)];
        memcpy(options, radarSettings, sizeof(options));
        const char* const keys[] = {"radarBrightness", "radarColorMode", "radarColor", "radarGrid", "radarGridBrightness", "radarGridColor"};
        const long limits[] = {255, 2, 0xFFFFFF, 1, RADAR_GRID_MAX, 0xFFFFFF};
        for (uint8_t i = 0; i < sizeof(limits) / sizeof(limits[0]); ++i) {
          if (!panelHttp.hasArg(keys[i])) continue;
          long value;
          if (!panelInteger(panelHttp.arg(keys[i]), value) || value < 0 || value > limits[i]) {
            panelError(400, "Недопустимые настройки радара");
            return;
          }
          switch (i) {
            case 0: options[1] = value; break;
            case 1: options[2] = value; break;
            case 2:
              options[3] = value >> 16;
              options[4] = value >> 8;
              options[5] = value;
              break;
            case 3: options[6] = (options[6] & ~RADAR_GRID_ENABLED) | (value ? RADAR_GRID_ENABLED : 0); break;
            case 4: options[6] = (options[6] & RADAR_GRID_ENABLED) | value; break;
            case 5:
              options[7] = value >> 16;
              options[8] = value >> 8;
              options[9] = value;
              break;
          }
        }
        if (!saveRadarSettings(options)) {
          panelError(500, "Не удалось сохранить настройки радара");
          return;
        }
      }
      for (uint8_t i = 0; i < 5; ++i) {
        if (clockSymbols[i] >= 0) saveClockSymbolColor(i, clockSymbols[i]);
      }
      uint8_t flags = panelEffectFlags();
      if (gridEnabled >= 0) flags = gridEnabled ? flags & ~ECG_GRID_OFF : flags | ECG_GRID_OFF;
      if (ecgRandom >= 0) flags = ecgRandom ? flags | ECG_RANDOM : flags & ~ECG_RANDOM;
      if (flags != panelEffectFlags()) savePanelEffectFlags(flags);
      for (uint8_t i = 0; i < sizeof(colors) / sizeof(colors[0]); ++i) {
        if (colors[i] >= 0) setPanelExtraColor(extraColors[i].kind, colors[i]);
      }
      if (lampColor >= 0) set_globalColor(lampColor);
      if (cubeMode >= 0) EEPROMwrite(CUBE_COLOR_MODE_ADDR, cubeMode);
      if (cubeColor >= 0) writeEffectRgb(CUBE_COLOR_ADDR, cubeColor);
      if (fireColor >= 0) writeEffectRgb(FIRE_COLOR_ADDR, fireColor);
      if (starsColor >= 0) writeEffectRgb(STARS_COLOR_ADDR, starsColor);
      if (curtainColor >= 0) writeEffectRgb(CURTAIN_COLOR_ADDR, curtainColor);
      if (rubikArea >= 0) EEPROMwrite(RUBIK_AREA_ADDR, rubikArea + 1);
      if (lampAutoColor >= 0) EEPROMwrite(LAMP_AUTO_COLOR_ADDR, lampAutoColor);
      if (lampSpeed >= 0) EEPROMwrite(LAMP_COLOR_SPEED_ADDR, lampSpeed + 1);
      if (wall >= 0) setPanelWallEffect(effect, wall == 1);
      if (pause >= 0) EEPROMwrite(effect == MC_CARDIOGRAM_LEGACY ? CARDIOGRAM_LEGACY_PAUSE_ADDR : CARDIOGRAM_PAUSE_ADDR, pause + 1);
      if (use >= 0) set_EffectUsage(effect, use);
      if (textOverlay >= 0) set_EffectTextOverlayUsage(effect, textOverlay);
      if (clockOverlay >= 0) set_EffectClockOverlayUsage(effect, clockOverlay);
      if (aircraftDirection >= 0) setPanelAircraftDirection(aircraftDirection);
      if (pinwheelAuto >= 0) setReferenceEffectOption(effect, 3, pinwheelAuto);
      if (fireworksLimit >= 3) setReferenceEffectOption(effect, 3, fireworksLimit == 3);
      if (ribbonOrientation >= 0) setReferenceEffectOption(effect, 3, ribbonOrientation);
      if (ribbonMovement >= 0) setReferenceEffectOption(effect, 5, ribbonMovement);
      set_EffectSpeed(effect, 255 - speed);
      set_EffectContrast(effect, contrast);
      set_EffectScaleParam(effect, density);
      set_EffectScaleParam2(effect, style);
    }
    if (effect == thisMode) {
      if (effect == MC_RAINBOW || effect == MC_PAINTBALL || effect == MC_BALLS ||
          effect == MC_SWIRL || effect == MC_CYCLON || effect == MC_PRIZMATA ||
          effect == MC_ARROWS || effect == MC_IMAGE || effect == MC_PATTERNS ||
          effect == MC_RUBIK || effect == MC_STARS || effect == MC_STARS2 || effect == MC_ANALYZER || effect == MC_TETRIS_RAIN ||
          effect == MC_TRAFFIC) loadingFlag = true;
      setTimersForMode(effect);
    }
    if (!commitPanelSettings()) {
      panelError(500, "Не удалось сохранить настройки эффекта");
      return;
    }
    if (panelHttp.arg("ack") == "1") {
      panelHttp.send_P(200, PSTR("application/json"), PSTR("{}"));
      return;
    }
    panelSettings(effect);
    return;
  } else if (action == "reboot") {
    panelRestart();
    return;
  } else if (action == "power") {
    const int on = panelNumber("on", 1);
    if (on < 0) { panelError(400, "Недопустимое состояние матрицы."); return; }
    if (on) turnOn();
    else turnOff();
  } else if (action == "panel") {
    const int brightness = panelNumber("brightness", 255), on = panelNumber("on", 1);
    if (brightness < 0 || on < 0) {
      panelError(400, "Invalid brightness or power");
      return;
    }
    set_globalBrightness(brightness);
    set_isTurnedOff(!on);
  } else if (action == "map") {
    const int index = panelNumber("index", MAX_MAP_FILES - 1);
    if (index < 0 || index >= mapListLen) { panelError(400, "Карта индексов недоступна"); return; }
    String name = mapFiles[index];
    name.toLowerCase();
    const int split = name.indexOf('x');
    const int width = name.substring(0, split).toInt(), height = name.substring(split + 1).toInt();
    if (split < 1 || name != String(width) + "x" + String(height) ||
        width < 8 || height < 8 || width > 64 || height > 64 || width * height > 1024) {
      panelError(400, "Недопустимый размер карты индексов");
      return;
    }
    if (panelPinConfig().dataCount > 1) {
      panelError(409, "Выберите общий DATA-выход перед включением карты индексов.");
      return;
    }
    putMatrixMapWidth(width);
    putMatrixMapHeight(height);
    putMatrixSegmentType(2);
    panelRestart();
    return;
  } else if (action == "geometry") {
    const int w = panelNumber("width", 64), h = panelNumber("height", 64);
    const int angle = panelNumber("angle", 3), direction = panelNumber("direction", 3);
    const int layout = panelNumber("layout", 1);
    const int columns = panelHttp.hasArg("columns") ? panelNumber("columns", 15) : 1;
    const int rows = panelHttp.hasArg("rows") ? panelNumber("rows", 15) : 1;
    const int segmentAngle = panelHttp.hasArg("segmentAngle") ? panelNumber("segmentAngle", 3) : 0;
    const int segmentDirection = panelHttp.hasArg("segmentDirection") ? panelNumber("segmentDirection", 3) : 1;
    const int segmentLayout = panelHttp.hasArg("segmentLayout") ? panelNumber("segmentLayout", 1) : 0;
    static const uint8_t directions[] = {0b0011, 0b1001, 0b1100, 0b0110};
    if (w < 4 || h < 4 || columns < 1 || rows < 1 || w * columns > 64 || h * rows > 64 ||
        w * h * columns * rows > 1024 || angle < 0 || direction < 0 ||
        layout < 0 || !(directions[angle] & (1 << direction)) ||
        segmentAngle < 0 || segmentDirection < 0 || segmentLayout < 0 ||
        !(directions[segmentAngle] & (1 << segmentDirection))) {
      panelError(400, "Invalid geometry (4..64 per side, up to 1024 pixels)");
      return;
    }
    if (panelPinConfig().dataCount > 1 && panelPinConfig().dataCount != columns * rows) {
      panelError(409, "Сначала переключитесь на общий DATA-выход, затем измените число модулей.");
      return;
    }
    putMatrixSegmentWidth(w);
    putMatrixSegmentHeight(h);
    putMatrixSegmentAngle(angle);
    putMatrixSegmentDirection(direction);
    putMatrixSegmentType(layout);
    putMetaMatrixWidth(columns);
    putMetaMatrixHeight(rows);
    putMetaMatrixAngle(segmentAngle);
    putMetaMatrixDirection(segmentDirection);
    putMetaMatrixType(segmentLayout);
    panelRestart();
    return;
  } else if (action == "gameDemo") {
    const int game = panelNumber("game", sizeof(PANEL_GAME_MODES) - 1);
    const int enabled = panelNumber("enabled", 1);
    if (game < 0 || enabled < 0) {
      panelError(400, "Недопустимая настройка демо игры");
      return;
    }
    set_EffectUsage(PANEL_GAME_MODES[game], enabled);
    if (!commitPanelSettings()) {
      panelError(500, "Не удалось сохранить настройку демо игры");
      return;
    }
    panelGameDemo();
    return;
  } else if (action == "game") {
    const int game = panelNumber("game", sizeof(PANEL_GAME_MODES) - 1);
    if (game < 0) {
      panelError(400, "Invalid game");
      return;
    }
    set_isTurnedOff(false);
    setManualModeTo(true);
    setEffect(PANEL_GAME_MODES[game]);
    gameDemo = false;
    gamePaused = true;
  } else if (action == "key") {
    const int key = panelNumber("key", 4);
    if (key < 0 || gameDemo || !(thisMode == MC_MAZE || thisMode == MC_SNAKE ||
                               thisMode == MC_TETRIS || thisMode == MC_ARKANOID || thisMode == MC_TENNIS_DEMO)) {
      panelError(409, "Start a game first");
      return;
    }
    buttons = key == 4 ? 5 : key;
    gamePaused = false;
    panelHttp.send(200, "application/json", "{}");
    return;
  } else {
    panelError(400, "Invalid action");
    return;
  }
  saveSettings();
  panelStatus();
}

static bool panelUploadAllowed() {
  return !panelRestartPending && panelHttp.header("X-Panel-Control") == "1";
}

constexpr uint32_t FIRMWARE_BLOCK_SIZE = 2048;
constexpr uint32_t FIRMWARE_IDLE_TIMEOUT = 30000;
static uint32_t firmwareSession, firmwareActivity;
static uint32_t firmwareExpected, firmwareWritten, firmwareBlockEnd;
static bool firmwareReceivingBlock, firmwareBlockComplete, firmwareCompleted;
static const char *firmwareUploadError;
static uint8_t firmwareUpdaterError, firmwareLastByte;

bool panelFirmwareBusy() {
  return firmwareSession != 0 || firmwareCompleted;
}

static void cancelPanelFirmware() {
  if (!firmwareSession) return;
#if defined(ESP8266)
  // One byte stays unwritten until HTTP parsing completes.
  Update.end(false);
#else
  Update.abort();
#endif
  firmwareSession = 0;
  firmwareReceivingBlock = false;
  firmwareBlockComplete = false;
  FastLED.show();
}

static void abortPanelFirmware() {
  long session;
  if (!panelUploadAllowed() || !panelInteger(panelHttp.arg("session"), session) ||
      session <= 0 || uint32_t(session) != firmwareSession) {
    panelError(409, "Сессия OTA уже завершена");
    return;
  }
  cancelPanelFirmware();
  panelHttp.send(200, "application/json", "{}");
}

static bool beginPanelFirmware(uint32_t size) {
#if defined(ESP8266)
  // Core 2.7.4 allocates 4 KiB above 8 KiB of free heap, or 256 B below it.
  // With fragmented heap, briefly reserve free memory so it picks the small buffer.
  constexpr uint32_t smallBufferThreshold = 2 * FLASH_SECTOR_SIZE;
  constexpr uint32_t allocationOverhead = 16;
  struct Reservation { Reservation *next; };
  Reservation *reserved = nullptr;
  if (ESP.getMaxFreeBlockSize() < FLASH_SECTOR_SIZE + allocationOverhead) {
    while (ESP.getFreeHeap() > smallBufferThreshold && ESP.getMaxFreeBlockSize() >= 512) {
      auto *block = static_cast<Reservation *>(malloc(256));
      if (!block) break;
      block->next = reserved;
      reserved = block;
    }
  }
  const uint32_t required = ESP.getFreeHeap() > smallBufferThreshold ? FLASH_SECTOR_SIZE : 256;
  const bool enoughMemory = ESP.getMaxFreeBlockSize() >= required + allocationOverhead;
  const bool started = enoughMemory && Update.begin(size);
  while (reserved) {
    auto *next = reserved->next;
    free(reserved);
    reserved = next;
  }
  if (!enoughMemory) {
    firmwareUploadError = "Недостаточно непрерывной ОЗУ для OTA";
    return false;
  }
  return started;
#else
  return Update.begin(size);
#endif
}

static void preparePanelFirmware() {
  if (!panelUploadAllowed() || panelFirmwareBusy()) {
    panelError(409, "Панель уже обновляется или перезапускается");
    return;
  }
  long session, size;
  if (!panelInteger(panelHttp.arg("session"), session) || session <= 0 ||
      !panelInteger(panelHttp.arg("size"), size) || size < 4096) {
    panelError(400, "Неверные параметры обновления");
    return;
  }
#if defined(ESP8266)
  if (uint32_t(size) > ESP.getFreeSketchSpace()) {
    panelError(400, "Недостаточно места для OTA. Используйте сжатый OTA-файл.");
    return;
  }
#endif
  if (!commitPanelSettings()) {
    panelError(500, "Не удалось сохранить настройки перед обновлением");
    return;
  }
  firmwareUploadError = nullptr;
  if (!beginPanelFirmware(size)) {
    if (firmwareUploadError) {
      panelError(503, firmwareUploadError);
    } else {
      String message = F("Не удалось начать запись прошивки. Код Update: ");
      message += Update.getError();
      panelError(500, message.c_str());
    }
    return;
  }
  firmwareSession = session;
  firmwareExpected = size;
  firmwareWritten = 0;
  firmwareActivity = millis();
  panelHttp.send_P(200, PSTR("application/json"), PSTR("{\"ready\":true}"));
  FastLED.show(0);
}

static void receivePanelFirmware() {
  HTTPUpload &upload = panelHttp.upload();
  if (upload.status == UPLOAD_FILE_START) {
    firmwareReceivingBlock = firmwareBlockComplete = false;
    firmwareUpdaterError = 0;
    firmwareUploadError = nullptr;
    if (!panelUploadAllowed() || firmwareCompleted) return;
    long session, size, offset;
    if (!panelInteger(panelHttp.arg("session"), session) || session <= 0 ||
        !panelInteger(panelHttp.arg("size"), size) || size < 4096 ||
        !panelInteger(panelHttp.arg("offset"), offset) || offset < 0 || offset >= size) {
      firmwareUploadError = "Неверные параметры блока OTA";
      return;
    }
    if (firmwareSession != uint32_t(session) || firmwareExpected != uint32_t(size) ||
        firmwareWritten != uint32_t(offset)) {
      firmwareUploadError = "Сессия OTA прервана или получен неверный номер блока";
      return;
    }
    firmwareActivity = millis();
    firmwareBlockEnd = min(firmwareExpected, firmwareWritten + FIRMWARE_BLOCK_SIZE);
    firmwareReceivingBlock = true;
  } else if (firmwareReceivingBlock && upload.status == UPLOAD_FILE_WRITE) {
    const size_t count = upload.currentSize;
    if (count > firmwareBlockEnd - firmwareWritten) {
      firmwareUploadError = "Получен блок неверного размера";
      cancelPanelFirmware();
      return;
    }
    const bool finalBytes = count && firmwareWritten + count == firmwareExpected;
    // Keep an incomplete Update until the HTTP parser confirms the final block.
    if (finalBytes) firmwareLastByte = upload.buf[count - 1];
    const size_t toWrite = count - finalBytes;
    if (toWrite && Update.write(upload.buf, toWrite) != toWrite) {
      firmwareUpdaterError = Update.getError();
      firmwareUploadError = "Ошибка при записи блока прошивки";
      cancelPanelFirmware();
      return;
    }
    firmwareWritten += count;
    firmwareActivity = millis();
    yield();
  } else if (firmwareReceivingBlock && upload.status == UPLOAD_FILE_END) {
    firmwareReceivingBlock = false;
    if (firmwareWritten == firmwareBlockEnd) {
      firmwareBlockComplete = true;
    } else {
      firmwareUploadError = "Блок прошивки получен не полностью";
      cancelPanelFirmware();
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED &&
             (firmwareReceivingBlock || firmwareBlockComplete)) {
    cancelPanelFirmware();
  }
}

static void finishPanelFirmware() {
  if (!panelUploadAllowed() || firmwareCompleted) {
    panelError(403, "Обновление запрещено");
    return;
  }
  if (firmwareBlockComplete) {
    firmwareBlockComplete = false;
    if (firmwareWritten == firmwareExpected) {
      if (Update.write(&firmwareLastByte, 1) == 1 && Update.end(false)) {
        firmwareSession = 0;
        firmwareCompleted = true;
      } else {
        firmwareUpdaterError = Update.getError();
        firmwareUploadError = "Проверка записанной прошивки не прошла";
        cancelPanelFirmware();
      }
    }
    if (!firmwareUploadError) {
      StaticJsonDocument<96> doc;
      doc["received"] = firmwareWritten;
      doc["restarting"] = firmwareCompleted;
      panelJson(doc);
      if (firmwareCompleted) schedulePanelRestart();
      return;
    }
  }
  String message = firmwareUploadError ? firmwareUploadError : "Блок прошивки не получен";
  if (firmwareUpdaterError) {
    message += F(". Код Update: ");
    message += firmwareUpdaterError;
  }
  panelError(400, message.c_str());
}

#if defined(ESP8266)
// Send the large page a piece at a time, leaving a loop iteration for rendering.
static WiFiClient panelPageClient;
static size_t panelPageOffset, panelPageHeaderSize;
static uint32_t panelPageProgressAt;
static char panelPageHeader[128];

static void startPanelPage() {
  panelPageClient = panelHttp.client();
  panelPageClient.setSync(false);
  panelPageClient.setTimeout(1);
  panelPageHeaderSize = snprintf(panelPageHeader, sizeof(panelPageHeader),
      "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %u\r\n"
      "Connection: close\r\n\r\n", unsigned(sizeof(PANEL_WEB) - 1));
  panelPageOffset = 0;
  panelPageProgressAt = millis();
}

static bool pollPanelPage() {
  if (!panelPageClient) {
    panelPageClient = WiFiClient();
    return false;
  }
  if (millis() - panelPageProgressAt >= 5000) {
    panelPageClient.stop(1);
    panelPageClient = WiFiClient();
    return false;
  }
  const size_t total = panelPageHeaderSize + sizeof(PANEL_WEB) - 1;
  const size_t capacity = panelPageClient.availableForWrite();
  if (capacity) {
    uint8_t bytes[1024];
    const size_t count = min(min(capacity, sizeof(bytes)), total - panelPageOffset);
    size_t headerCount = 0;
    if (panelPageOffset < panelPageHeaderSize) {
      headerCount = min(count, panelPageHeaderSize - panelPageOffset);
      memcpy(bytes, panelPageHeader + panelPageOffset, headerCount);
    }
    if (count > headerCount) {
      memcpy_P(bytes + headerCount, PANEL_WEB + panelPageOffset + headerCount - panelPageHeaderSize,
               count - headerCount);
    }
    const size_t written = panelPageClient.write(bytes, count);
    panelPageOffset += written;
    if (written) panelPageProgressAt = millis();
    if (panelPageOffset == total) panelPageClient = WiFiClient();
  }
  return true;
}
#endif

static void downloadPanelBackup() {
  if (!panelUploadAllowed()) { panelError(403, "Требуется заголовок управления"); return; }
  if (!commitPanelSettings()) { panelError(500, "Не удалось сохранить настройки"); return; }
  panelHttp.sendHeader("Content-Disposition", "attachment; filename=GyverPanelWiFi-eeprom.bin");
  panelHttp.sendHeader("Cache-Control", "no-store");
  panelHttp.setContentLength(EEPROM_MAX);
  panelHttp.send(200, "application/octet-stream", "");
  auto client = panelHttp.client();
  uint8_t block[256];
  for (uint16_t offset = 0; offset < EEPROM_MAX; offset += sizeof(block)) {
    const size_t count = min(sizeof(block), size_t(EEPROM_MAX - offset));
    for (size_t i = 0; i < count; ++i) block[i] = EEPROMread(offset + i);
    if (client.write(block, count) != count) break;
  }
}

static uint8_t *panelBackupUpload;
static size_t panelBackupSize;

static void clearPanelBackupUpload() {
  delete[] panelBackupUpload;
  panelBackupUpload = nullptr;
  panelBackupSize = 0;
}

static void receivePanelBackup() {
  HTTPUpload &upload = panelHttp.upload();
  if (upload.status == UPLOAD_FILE_START) {
    clearPanelBackupUpload();
    if (panelUploadAllowed()) panelBackupUpload = new (std::nothrow) uint8_t[EEPROM_MAX];
  } else if (upload.status == UPLOAD_FILE_WRITE && panelBackupUpload) {
    if (upload.currentSize > EEPROM_MAX - panelBackupSize) {
      clearPanelBackupUpload();
      return;
    }
    memcpy(panelBackupUpload + panelBackupSize, upload.buf, upload.currentSize);
    panelBackupSize += upload.currentSize;
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    clearPanelBackupUpload();
  }
}

static void finishPanelBackup() {
  if (!panelUploadAllowed()) {
    clearPanelBackupUpload();
    panelError(403, "Требуется заголовок управления");
    return;
  }
  if (!panelBackupUpload || panelBackupSize != EEPROM_MAX || panelBackupUpload[0] != EEPROM_OK) {
    clearPanelBackupUpload();
    panelError(400, "Неверный файл резервной копии EEPROM");
    return;
  }
  for (uint16_t i = 0; i < EEPROM_MAX; ++i) EEPROMwrite(i, panelBackupUpload[i]);
  clearPanelBackupUpload();
  if (!commitPanelSettings()) { panelError(500, "Ошибка восстановления EEPROM"); return; }
  panelRestart();
}

void startPanelHttp() {
  const char *keys[] = {"X-Panel-Control"};
  // Match the array overload on both ESP8266 2.x and 3.x.
  panelHttp.collectHeaders(static_cast<const char **>(keys), size_t(1));
  panelHttp.on("/", HTTP_GET, []() {
#if defined(ESP8266)
    startPanelPage();
#else
    panelHttp.send_P(200, "text/html; charset=utf-8", PANEL_WEB);
#endif
  });
  panelHttp.on("/api/v1/backup", HTTP_GET, downloadPanelBackup);
  panelHttp.on("/api/v1/backup", HTTP_POST, finishPanelBackup, receivePanelBackup);
  panelHttp.on("/api/v1/preferences", HTTP_GET, panelPreferences);
  panelHttp.on("/api/v1/text", HTTP_GET, panelReadText);
  panelHttp.on("/api/v1/maps", HTTP_GET, []() {
    DynamicJsonDocument doc(512);
    JsonArray maps = doc["maps"].to<JsonArray>();
    for (uint8_t index = 0; index < mapListLen; ++index) maps.add(mapFiles[index]);
    doc["sd"] = USE_SD == 1;
    panelJson(doc);
  });
  panelHttp.on("/api/v1/effect-sync", HTTP_GET, effectSyncStatus);
  panelHttp.on("/api/v1/wall", HTTP_GET, panelWallStatus);
  panelHttp.on("/api/v1/network", HTTP_GET, panelNetwork);
  panelHttp.on("/api/v1/time-sync", HTTP_GET, panelTimeSyncStatus);
#if USE_WEATHER == 1
  panelHttp.on("/api/v1/weather", HTTP_GET, panelWeather);
#endif
  panelHttp.on("/api/v1/firmware-start", HTTP_POST, preparePanelFirmware);
  panelHttp.on("/api/v1/firmware", HTTP_POST, finishPanelFirmware, receivePanelFirmware);
  panelHttp.on("/api/v1/firmware-abort", HTTP_POST, abortPanelFirmware);
  panelHttp.on("/api/v1/status", HTTP_GET, panelStatus);
  panelHttp.on("/api/v1/game-demo", HTTP_GET, panelGameDemo);
  panelHttp.on("/api/v1/pins", HTTP_GET, panelPinsStatus);
  panelHttp.on("/api/v1/effects", HTTP_GET, []() {
    panelHttp.sendHeader("Cache-Control", "no-store");
    panelHttp.sendHeader("X-Effect-Count", String(MAX_EFFECT));
    panelHttp.send_P(200, PSTR("text/plain; charset=utf-8"), reinterpret_cast<PGM_P>(EFFECT_LIST));
  });
  panelHttp.on("/api/v1/effect", HTTP_GET, []() {
    const int effect = panelNumber("id", MAX_EFFECT - 1);
    if (effect < 0) panelError(400, "Invalid effect ID");
    else if (removedEffect(effect)) panelError(404, "Эффект удалён");
    else panelSettings(effect);
  });
  panelHttp.on("/api/v1/control", HTTP_POST, panelWrite);
  panelHttp.begin();
}

void schedulePanelRestart() {
  panelRestartAt = millis();
  panelRestartPending = true;
}

void pollPanelHttp() {
  if (panelRestartPending && millis() - panelRestartAt >= 500) ESP.restart();
#if defined(ESP8266)
  if (pollPanelPage()) return;
#endif
  panelHttp.handleClient();
  if (firmwareSession && millis() - firmwareActivity >= FIRMWARE_IDLE_TIMEOUT) {
    cancelPanelFirmware();
  }
}
