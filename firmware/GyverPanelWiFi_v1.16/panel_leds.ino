// EEPROM value 0 means the sketch default. GPIO changes take effect at boot.
constexpr uint16_t PANEL_LED_GPIO_ADDRESS = 282;

#if defined(ESP8266)
#define PANEL_LED_CHOICES(X) X(2) X(4) X(5) X(12) X(13) X(14)
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
#define PANEL_LED_CHOICES(X) X(2) X(4) X(5) X(12) X(13) X(14) X(16) X(17) X(18)
#else
#define PANEL_LED_CHOICES(X) X(2) X(4) X(13) X(14) X(18) X(19) X(21) X(22) X(23) X(25) X(26) X(27) X(32) X(33)
#endif

static bool panelGpioAvailable(int gpio) {
  if (gpio == PIN_BTN) return false;
#if USE_POWER == 1
  if (gpio == POWER_PIN) return false;
#endif
#if USE_TM1637 == 1
  if (gpio == DIO || gpio == CLK) return false;
#endif
#if USE_SD == 1
  if (gpio == SD_CS_PIN || gpio == SCK || gpio == MISO || gpio == MOSI) return false;
#endif
  return true;
}

bool panelGpioAllowed(int gpio) {
  switch (gpio) {
#define PANEL_GPIO_CASE(pin) case pin:
    PANEL_LED_CHOICES(PANEL_GPIO_CASE)
#undef PANEL_GPIO_CASE
      return panelGpioAvailable(gpio);
    default: return false;
  }
}

uint8_t panelLedGpio() {
  const int gpio = int(EEPROMread(PANEL_LED_GPIO_ADDRESS)) - 1;
  return panelGpioAllowed(gpio) ? gpio : LED_PIN;
}

void savePanelLedGpio(uint8_t gpio) {
  EEPROMwrite(PANEL_LED_GPIO_ADDRESS, gpio + 1);
}

void startPanelLeds() {
  switch (panelLedGpio()) {
#define PANEL_GPIO_INIT(pin) case pin: FastLED.addLeds<WS2812, pin, COLOR_ORDER>(leds, NUM_LEDS).setCorrection(TypicalLEDStrip); break;
    PANEL_LED_CHOICES(PANEL_GPIO_INIT)
#undef PANEL_GPIO_INIT
    default:
      FastLED.addLeds<WS2812, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS).setCorrection(TypicalLEDStrip);
  }
}
