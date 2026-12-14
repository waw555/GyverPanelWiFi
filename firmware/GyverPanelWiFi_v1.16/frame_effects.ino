#include "src/frame_effects/neon_wave.h"
// GPF1: magic, width, height, frame count, FPS, title[32], then RGB frames (top row first).
static File activeFrameEffect;
static bool activeFlashEffect;
static uint8_t frameEffectWidth, frameEffectHeight, frameEffectCount, frameEffectFps;
static uint32_t frameEffectStart;
static int16_t previousFrameEffect = -1;
static uint8_t *frameEffectPixels;

static String frameEffectPath(uint8_t slot) { return "/effects/" + String(slot) + ".gpf"; }

static bool frameEffectHeader(File &file, uint8_t *header) {
  if (!file || file.read(header, FRAME_EFFECT_HEADER) != FRAME_EFFECT_HEADER ||
      memcmp(header, "GPF1", 4) != 0 || !header[4] || header[4] > 32 ||
      !header[5] || header[5] > 32 || !header[6] || !header[7] || header[7] > 30 ||
      !header[8] || !memchr(header + 8, 0, 32)) return false;
  return file.size() <= FRAME_EFFECT_LIMIT && file.size() ==
    FRAME_EFFECT_HEADER + uint32_t(header[4]) * header[5] * header[6] * 3;
}

String frameEffectName(uint8_t slot) {
  if (slot == FRAME_EFFECT_SLOTS) {
    char title[32];
    memcpy_P(title, NEON_WAVE_GPF + 8, sizeof(title));
    return String(title);
  }
  File file = LittleFS.open(frameEffectPath(slot), "r");
  uint8_t header[FRAME_EFFECT_HEADER];
  return frameEffectHeader(file, header) ? String(reinterpret_cast<const char *>(header + 8)) : String();
}

void stopFrameEffect() {
  if (!activeFrameEffect && !activeFlashEffect) return;
  activeFrameEffect.close();
  activeFlashEffect = false;
  free(frameEffectPixels);
  frameEffectPixels = nullptr;
  loadingFlag = true;
}

bool startFrameEffect(uint8_t slot) {
  File file;
  uint8_t header[FRAME_EFFECT_HEADER];
  const bool flash = slot == FRAME_EFFECT_SLOTS;
  if (flash) {
    memcpy_P(header, NEON_WAVE_GPF, sizeof(header));
  } else {
    file = LittleFS.open(frameEffectPath(slot), "r");
    if (!frameEffectHeader(file, header)) return false;
  }
  uint8_t *pixels = nullptr;
  if (!flash) {
    pixels = static_cast<uint8_t *>(malloc(uint16_t(header[4]) * header[5] * 3));
    if (!pixels) return false;
  }
  turnOn();
  setManualModeTo(true);
  stopFrameEffect();
  overlayDelayed = false;
  frameEffectPixels = pixels;
  activeFrameEffect = file;
  activeFlashEffect = flash;
  frameEffectWidth = header[4];
  frameEffectHeight = header[5];
  frameEffectCount = header[6];
  frameEffectFps = header[7];
  frameEffectStart = millis();
  previousFrameEffect = -1;
  return true;
}

bool renderFrameEffect() {
  if ((!activeFrameEffect && !activeFlashEffect) || isTurnedOff || isAlarming || isAlarmActive) return false;
  const uint8_t frame = (uint64_t(millis() - frameEffectStart) * frameEffectFps / 1000) % frameEffectCount;
  if (frame == previousFrameEffect) return true;
  const uint16_t bytes = uint16_t(frameEffectWidth) * frameEffectHeight * 3;
  const uint32_t offset = FRAME_EFFECT_HEADER + uint32_t(frame) * bytes;
  if (!activeFlashEffect && (!activeFrameEffect.seek(offset) ||
      activeFrameEffect.read(frameEffectPixels, bytes) != bytes)) {
    stopFrameEffect();
    return false;
  }
  for (uint8_t y = 0; y < pHEIGHT; ++y) {
    const uint16_t row = uint16_t(pHEIGHT - 1 - y) * frameEffectHeight / pHEIGHT;
    for (uint8_t x = 0; x < pWIDTH; ++x) {
      const uint16_t column = uint16_t(x) * frameEffectWidth / pWIDTH;
      const uint16_t index = (row * frameEffectWidth + column) * 3;
      if (activeFlashEffect) {
        const uint8_t *rgb = NEON_WAVE_GPF + offset + index;
        drawPixelXY(x, y, CRGB(pgm_read_byte(rgb), pgm_read_byte(rgb + 1), pgm_read_byte(rgb + 2)));
      } else {
        const uint8_t *rgb = frameEffectPixels + index;
        drawPixelXY(x, y, CRGB(rgb[0], rgb[1], rgb[2]));
      }
    }
  }
  previousFrameEffect = frame;
  FastLED.show(globalBrightness);
  return true;
}

int installFrameEffect(const char *temporary) {
  File file = LittleFS.open(temporary, "r");
  uint8_t header[FRAME_EFFECT_HEADER];
  const bool valid = frameEffectHeader(file, header);
  file.close();
  if (!valid) return -1;
  LittleFS.mkdir("/effects");
  for (uint8_t slot = 0; slot < FRAME_EFFECT_SLOTS; ++slot) {
    const String path = frameEffectPath(slot);
    if (!LittleFS.exists(path)) return LittleFS.rename(temporary, path) ? slot : -1;
  }
  return -1;
}

bool removeFrameEffect(uint8_t slot) {
  if (slot >= FRAME_EFFECT_SLOTS) return false;
  stopFrameEffect();
  return LittleFS.remove(frameEffectPath(slot));
}
