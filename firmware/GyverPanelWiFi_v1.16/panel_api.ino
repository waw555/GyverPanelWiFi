#if defined(ESP8266)
#include <ESP8266WebServer.h>
static ESP8266WebServer panelHttp(80);
#else
#include <WebServer.h>
static WebServer panelHttp(80);
#endif
#include "panel_web.h"

static uint32_t panelRestartAt;
static bool panelRestartPending;

static void panelJson(const JsonDocument &doc) {
  String response;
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
  switch (effect) {
    case MC_GREEN_RADAR: return second ? F("Длина послесвечения") : F("Количество отметок");
    case MC_VERTICAL_DNA: return second ? F("Шаг перемычек") : F("Частота витков");
    case MC_RAINBOW_RIBBON: return second ? F("Ширина ленты") : F("Длина ленты");
    case MC_COLOR_PINWHEEL: return second ? F("Ширина лучей") : F("Число лучей");
    case MC_CARDIOGRAM_SWEEP: return second ? F("Яркость сетки") : F("Длина послесвечения");
    case MC_BLUE_GALAXY: return second ? F("Неровность колец") : F("Число колец");
  }
  if (effect >= MC_GENERATIVE_FIRST) return second ? F("Сдвиг палитры") : F("Порог заполнения");
  return second ? getParam2ForMode(effect) : getParamForMode(effect);
}

static void panelSettings(uint8_t effect) {
  StaticJsonDocument<512> doc;
  doc["id"] = effect;
  doc["speed"] = 255 - getEffectSpeed(effect);
  doc["contrast"] = getEffectContrast(effect);
  doc["density"] = getScaleForEffect(effect);
  doc["style"] = getScaleForEffect2(effect);
  doc["densityControl"] = panelEffectControl(effect, false);
  doc["styleControl"] = panelEffectControl(effect, true);
  panelJson(doc);
}

static void panelStatus() {
  StaticJsonDocument<512> doc;
  doc["version"] = FIRMWARE_VER;
  doc["effect"] = thisMode;
  doc["brightness"] = globalBrightness;
  doc["on"] = !isTurnedOff;
  doc["width"] = pWIDTH;
  doc["height"] = pHEIGHT;
  doc["angle"] = sCONNECTION_ANGLE;
  doc["direction"] = sSTRIP_DIRECTION;
  doc["layout"] = sMATRIX_TYPE;
  doc["game"] = thisMode == MC_MAZE || thisMode == MC_SNAKE || thisMode == MC_TETRIS || thisMode == MC_ARKANOID;
  panelJson(doc);
}

void resetPanelEffect(uint8_t effect) {
  const uint8_t density = effect == MC_FIRE ? 0 : (effect == MC_BALL ? min(5, minDim / 4) : 50);
  const uint8_t style = effect == MC_PAINTBALL || effect == MC_SWIRL ? 1 : 0;
  set_EffectSpeed(effect, D_EFFECT_SPEED);
  set_EffectContrast(effect, 128);
  set_EffectScaleParam(effect, density);
  set_EffectScaleParam2(effect, style);
}

static void panelWrite() {
  // A cross-origin browser request cannot add this header without a CORS grant.
  if (panelHttp.header("X-Panel-Control") != "1") {
    panelError(403, "Missing control header");
    return;
  }
  if (panelRestartPending) {
    panelError(503, "Restart scheduled");
    return;
  }

  const String action = panelHttp.arg("action");
  const int effect = panelNumber("id", MAX_EFFECT - 1);
  if (action == "select" && effect >= 0) {
    set_isTurnedOff(false);
    setManualModeTo(true);
    setEffect(effect);
  } else if ((action == "effect" || action == "reset") && effect >= 0) {
    if (action == "reset") {
      resetPanelEffect(effect);
    } else {
      const int speed = panelNumber("speed", 255), contrast = panelNumber("contrast", 255);
      const int density = panelNumber("density", 255), style = panelNumber("style", 255);
      if (speed < 0 || contrast < 10 || density < 0 || style < 0) {
        panelError(400, "Invalid effect settings");
        return;
      }
      set_EffectSpeed(effect, 255 - speed);
      set_EffectContrast(effect, contrast);
      set_EffectScaleParam(effect, density);
      set_EffectScaleParam2(effect, style);
    }
    if (effect == thisMode) setTimersForMode(effect);
    saveSettings();
    panelSettings(effect);
    return;
  } else if (action == "panel") {
    const int brightness = panelNumber("brightness", 255), on = panelNumber("on", 1);
    if (brightness < 0 || on < 0) {
      panelError(400, "Invalid brightness or power");
      return;
    }
    set_globalBrightness(brightness);
    set_isTurnedOff(!on);
  } else if (action == "geometry") {
    const int w = panelNumber("width", 64), h = panelNumber("height", 64);
    const int angle = panelNumber("angle", 3), direction = panelNumber("direction", 3);
    const int layout = panelNumber("layout", 1);
    static const uint8_t directions[] = {0b0011, 0b1001, 0b1100, 0b0110};
    if (w < 4 || h < 4 || w * h > 1024 || angle < 0 || direction < 0 ||
        layout < 0 || !(directions[angle] & (1 << direction))) {
      panelError(400, "Invalid geometry (4..64 per side, up to 1024 pixels)");
      return;
    }
    putMatrixSegmentWidth(w);
    putMatrixSegmentHeight(h);
    putMatrixSegmentAngle(angle);
    putMatrixSegmentDirection(direction);
    putMatrixSegmentType(layout);
    putMetaMatrixWidth(1);
    putMetaMatrixHeight(1);
    saveSettings();
    panelHttp.send(202, "application/json", "{\"restarting\":true}");
    panelRestartAt = millis();
    panelRestartPending = true;
    return;
  } else if (action == "game") {
    const int game = panelNumber("game", 3);
    static const uint8_t modes[] = {MC_MAZE, MC_SNAKE, MC_TETRIS, MC_ARKANOID};
    if (game < 0) {
      panelError(400, "Invalid game");
      return;
    }
    set_isTurnedOff(false);
    setManualModeTo(true);
    setEffect(modes[game]);
    gameDemo = false;
    gamePaused = true;
  } else if (action == "key") {
    const int key = panelNumber("key", 4);
    if (key < 0 || gameDemo || !(thisMode == MC_MAZE || thisMode == MC_SNAKE ||
                               thisMode == MC_TETRIS || thisMode == MC_ARKANOID)) {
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

void startPanelHttp() {
  const char *keys[] = {"X-Panel-Control"};
  // Match the array overload on both ESP8266 2.x and 3.x.
  panelHttp.collectHeaders(static_cast<const char **>(keys), size_t(1));
  panelHttp.on("/", HTTP_GET, []() {
    panelHttp.send_P(200, "text/html; charset=utf-8", PANEL_WEB);
  });
  panelHttp.on("/api/v1/status", HTTP_GET, panelStatus);
  panelHttp.on("/api/v1/effects", HTTP_GET, []() {
    panelHttp.send(200, "text/plain; charset=utf-8", String(EFFECT_LIST));
  });
  panelHttp.on("/api/v1/effect", HTTP_GET, []() {
    const int effect = panelNumber("id", MAX_EFFECT - 1);
    if (effect < 0) panelError(400, "Invalid effect ID");
    else panelSettings(effect);
  });
  panelHttp.on("/api/v1/control", HTTP_POST, panelWrite);
  panelHttp.begin();
}

void pollPanelHttp() {
  panelHttp.handleClient();
  if (panelRestartPending && millis() - panelRestartAt >= 500) ESP.restart();
}
