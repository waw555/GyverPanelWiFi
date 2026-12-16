bool validPanelHostname(const String &name) {
  if (!name.length() || name.length() > PANEL_HOST_MAX ||
      name[0] == '-' || name[name.length() - 1] == '-') return false;
  for (size_t i = 0; i < name.length(); ++i) {
    const char c = name[i];
    if (!(c == '-' || (c >= '0' && c <= '9') ||
          (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))) return false;
  }
  return true;
}

uint8_t cardiogramPauseSeconds(uint16_t address) {
  const uint8_t stored = EEPROMread(address);
  return stored && stored <= 31 ? stored - 1 : (address == CARDIOGRAM_PAUSE_ADDR ? ECG_PAUSE_DEFAULT : CARDIOGRAM_PAUSE_DEFAULT);
}

static bool wiringTestActive;
static uint32_t wiringTestStarted;
static uint32_t wiringTestPixel;

void startPanelWiringTest() {
  setPanelPower(true);
  wiringTestActive = true;
  wiringTestStarted = millis();
  wiringTestPixel = NUM_LEDS;
}

void stopPanelWiringTest() {
  if (!wiringTestActive) return;
  wiringTestActive = false;
  FastLED.clear(true);
  setPanelPower(!wallIsFollower(panelWallRole()) && (!isTurnedOff || isAlarming));
  loadingFlag = true;
}

bool runPanelWiringTest() {
  if (!wiringTestActive) return false;
  const uint16_t stepTime = NUM_LEDS <= 256 ? 65 : 35;
  const uint32_t now = millis();
  if (wiringTestPixel == NUM_LEDS) {
    wiringTestPixel = 0;
  } else {
    if (now - wiringTestStarted < stepTime) return true;
    if (++wiringTestPixel == NUM_LEDS) {
      stopPanelWiringTest();
      return false;
    }
  }
  wiringTestStarted = now;
  FastLED.clear();
  if (!wiringTestPixel) leds[wiringTestPixel] = CRGB::Green;
  else if (wiringTestPixel + 1 == NUM_LEDS) leds[wiringTestPixel] = CRGB::Red;
  else leds[wiringTestPixel] = CRGB::White;
  FastLED.show(min(globalBrightness, uint8_t(96)));
  return true;
}
