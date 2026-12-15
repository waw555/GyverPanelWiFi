// The first DATA pin remains compatible with backups and the original API.
constexpr uint16_t PANEL_LED_GPIO_ADDRESS = 282;
constexpr uint16_t PANEL_PINS_ADDRESS = 96;
constexpr uint8_t PANEL_PINS_MARKER = 0xD6;
constexpr uint8_t PANEL_PINS_DATA = 2;
constexpr uint8_t PANEL_PINS_POWER = PANEL_PINS_DATA + PANEL_MAX_DATA_PINS;
constexpr uint8_t PANEL_PINS_BUTTON = PANEL_PINS_POWER + 2;
constexpr uint8_t PANEL_PINS_BUTTON_LEVEL = PANEL_PINS_BUTTON + PANEL_BUTTON_COUNT;
static_assert(PANEL_PINS_ADDRESS + PANEL_PINS_BUTTON_LEVEL <= 119, "Pin settings overlap the NTP hostname");

#if defined(ESP8266)
#define PANEL_LED_CHOICES(X) X(2) X(4) X(5) X(12) X(13) X(14)
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
#define PANEL_LED_CHOICES(X) X(2) X(4) X(5) X(12) X(13) X(14) X(16) X(17) X(18)
#else
#define PANEL_LED_CHOICES(X) X(2) X(4) X(13) X(14) X(18) X(19) X(21) X(22) X(23) X(25) X(26) X(27) X(32) X(33)
#endif

static PanelPinConfig panelPins;
static bool panelPowerOn;

static bool panelGpioAvailable(int gpio) {
#if USE_TM1637 == 1
  if (gpio == DIO || gpio == CLK) return false;
#endif
#if USE_SD == 1
  if (gpio == SD_CS_PIN || gpio == SCK || gpio == MISO || gpio == MOSI) return false;
#endif
  return gpio >= 0 && gpio <= 39;
}

bool panelGpioAllowed(int gpio) {
  switch (gpio) {
#define PANEL_GPIO_CASE(pin) case pin:
    PANEL_LED_CHOICES(PANEL_GPIO_CASE)
#undef PANEL_GPIO_CASE
      return panelGpioAvailable(gpio);
    default: return gpio == LED_PIN && panelGpioAvailable(gpio);
  }
}

bool panelPowerGpioAllowed(int gpio) {
#if defined(ESP8266)
  return (gpio == 16 && panelGpioAvailable(gpio)) || (gpio != 2 && panelGpioAllowed(gpio));
#else
  return panelGpioAllowed(gpio) || (gpio == POWER_PIN && panelGpioAvailable(gpio));
#endif
}

bool panelButtonGpioAllowed(int gpio) {
#if defined(ESP8266)
  if (gpio == 0 || gpio == 16) return panelGpioAvailable(gpio);
#endif
  return (gpio == PIN_BTN && panelGpioAvailable(gpio)) || panelGpioAllowed(gpio);
}

uint16_t panelDataModules() {
  return sMATRIX_TYPE == 2 ? 1 : uint16_t(mWIDTH) * mHEIGHT;
}

const PanelPinConfig &panelPinConfig() {
  return panelPins;
}

bool checkPanelPins(const PanelPinConfig &config) {
  if (config.dataCount < 1 || config.dataCount > PANEL_MAX_DATA_PINS ||
      (config.dataCount > 1 && (config.dataCount != panelDataModules() ||
                               uint32_t(sWIDTH) * sHEIGHT * config.dataCount != NUM_LEDS))) return false;
  uint64_t occupied = 0;
  auto claim = [&occupied](int gpio) {
    const uint64_t bit = uint64_t(1) << gpio;
    if (occupied & bit) return false;
    occupied |= bit;
    return true;
  };
  for (uint8_t i = 0; i < config.dataCount; ++i) {
    if (!panelGpioAllowed(config.data[i]) || !claim(config.data[i])) return false;
  }
  if (config.power != -1 &&
      (!panelPowerGpioAllowed(config.power) || !claim(config.power))) return false;
  for (int gpio : config.button) {
    if (gpio != -1 && (!panelButtonGpioAllowed(gpio) || !claim(gpio))) return false;
  }
  return true;
}

static int8_t readPanelPin(uint8_t offset) {
  const uint8_t stored = EEPROMread(PANEL_PINS_ADDRESS + offset);
  return stored > 40 ? -2 : int(stored) - 1;
}

void loadPanelPins() {
  panelPins = {};
  if (EEPROMread(PANEL_PINS_ADDRESS) == PANEL_PINS_MARKER) {
    panelPins.dataCount = EEPROMread(PANEL_PINS_ADDRESS + 1);
    for (uint8_t i = 0; i < PANEL_MAX_DATA_PINS; ++i) panelPins.data[i] = readPanelPin(PANEL_PINS_DATA + i);
    panelPins.power = readPanelPin(PANEL_PINS_POWER);
    panelPins.powerActiveLow = EEPROMread(PANEL_PINS_ADDRESS + PANEL_PINS_POWER + 1) == 1;
    for (uint8_t i = 0; i < PANEL_BUTTON_COUNT; ++i) panelPins.button[i] = readPanelPin(PANEL_PINS_BUTTON + i);
    panelPins.powerButtonActiveHigh = EEPROMread(PANEL_PINS_ADDRESS + PANEL_PINS_BUTTON_LEVEL) == 1;
    if (checkPanelPins(panelPins)) return;
    DEBUGLN(F("[GPIO] invalid saved assignment; using sketch defaults"));
  }
  panelPins.dataCount = 1;
  const int oldGpio = int(EEPROMread(PANEL_LED_GPIO_ADDRESS)) - 1;
  panelPins.data[0] = panelGpioAllowed(oldGpio) ? oldGpio : LED_PIN;
  panelPins.power = -1;
#if USE_POWER == 1
  if (POWER_PIN != panelPins.data[0] && panelPowerGpioAllowed(POWER_PIN)) panelPins.power = POWER_PIN;
#endif
  panelPins.powerActiveLow = POWER_ON == LOW;
  for (auto &gpio : panelPins.button) gpio = -1;
  if (PIN_BTN != panelPins.data[0] && PIN_BTN != panelPins.power && panelButtonGpioAllowed(PIN_BTN)) {
    panelPins.button[0] = PIN_BTN;
  }
  panelPins.powerButtonActiveHigh = BUTTON_TYPE == 0;
}

void savePanelPins(const PanelPinConfig &config) {
  EEPROMwrite(PANEL_PINS_ADDRESS + 1, config.dataCount);
  for (uint8_t i = 0; i < PANEL_MAX_DATA_PINS; ++i) {
    EEPROMwrite(PANEL_PINS_ADDRESS + PANEL_PINS_DATA + i, i < config.dataCount ? config.data[i] + 1 : 0);
  }
  EEPROMwrite(PANEL_LED_GPIO_ADDRESS, config.data[0] + 1);
  EEPROMwrite(PANEL_PINS_ADDRESS + PANEL_PINS_POWER, config.power + 1);
  EEPROMwrite(PANEL_PINS_ADDRESS + PANEL_PINS_POWER + 1, config.powerActiveLow);
  for (uint8_t i = 0; i < PANEL_BUTTON_COUNT; ++i) {
    EEPROMwrite(PANEL_PINS_ADDRESS + PANEL_PINS_BUTTON + i, config.button[i] + 1);
  }
  EEPROMwrite(PANEL_PINS_ADDRESS + PANEL_PINS_BUTTON_LEVEL, config.powerButtonActiveHigh);
  EEPROMwrite(PANEL_PINS_ADDRESS, PANEL_PINS_MARKER);
}

uint8_t panelLedGpio() {
  return panelPins.data[0];
}

void startPanelLeds() {
  const uint16_t length = panelPins.dataCount == 1 ? NUM_LEDS : uint16_t(sWIDTH) * sHEIGHT;
  for (uint8_t module = 0; module < panelPins.dataCount; ++module) {
    CRGB *pixels = leds + module * length;
    switch (panelPins.data[module]) {
#define PANEL_GPIO_INIT(pin) case pin: FastLED.addLeds<WS2812, pin, COLOR_ORDER>(pixels, length).setCorrection(TypicalLEDStrip); break;
      PANEL_LED_CHOICES(PANEL_GPIO_INIT)
#undef PANEL_GPIO_INIT
      default:
        FastLED.addLeds<WS2812, LED_PIN, COLOR_ORDER>(pixels, length).setCorrection(TypicalLEDStrip);
    }
  }
}

void setPanelPower(bool on) {
  if (panelPins.power < 0 || on == panelPowerOn) return;
  if (!on) FastLED.clear(true);
  digitalWrite(panelPins.power, on != panelPins.powerActiveLow ? HIGH : LOW);
  panelPowerOn = on;
}

void startPanelPinControls() {
  if (panelPins.power >= 0) {
    digitalWrite(panelPins.power, panelPins.powerActiveLow ? HIGH : LOW);
    pinMode(panelPins.power, OUTPUT);
  }
  for (uint8_t i = 0; i < PANEL_BUTTON_COUNT; ++i) {
    const int gpio = panelPins.button[i];
    if (gpio < 0) continue;
    const bool activeHigh = i == 0 && panelPins.powerButtonActiveHigh;
#if defined(ESP8266)
    pinMode(gpio, activeHigh || gpio == 16 ? INPUT : INPUT_PULLUP);
#else
    pinMode(gpio, activeHigh ? INPUT : INPUT_PULLUP);
#endif
  }
}

void tickPanelPowerButton() {
  const int gpio = panelPins.button[0];
  butt.tick(gpio >= 0 && digitalRead(gpio) == (panelPins.powerButtonActiveHigh ? HIGH : LOW));
}

void pollPanelDirections() {
  static GButton directionButtons[PANEL_BUTTON_COUNT - 1];
  for (uint8_t i = 1; i < PANEL_BUTTON_COUNT; ++i) {
    const int gpio = panelPins.button[i];
    if (gpio < 0) continue;
    GButton &button = directionButtons[i - 1];
    button.tick(digitalRead(gpio) == LOW);
    if (!button.isPress() && !button.isStep()) continue;
    if (isAlarming || isAlarmActive) {
      stopAlarm();
      continue;
    }
    if (isTurnedOff) continue;
    const bool playing = !gameDemo && (thisMode == MC_MAZE || thisMode == MC_SNAKE ||
                                      thisMode == MC_TETRIS || thisMode == MC_ARKANOID || thisMode == MC_TENNIS_DEMO);
    if (playing) {
      buttons = i - 1;
      gamePaused = false;
    } else if (i == 1 || i == 3) {
      brightDirection = i == 1;
      processButtonStep();
    } else {
      resetModes();
      setManualModeTo(true);
      if (i == 2) nextMode();
      else prevMode();
    }
  }
}
