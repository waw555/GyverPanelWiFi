#pragma once

// Brightness mask from LED_Matrix.ino, in top-to-bottom order.
static const uint8_t MATRIX_WAVE_MASK[16][16] PROGMEM = {
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {255, 127, 25, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 25, 127},
  {255, 255, 127, 51, 0, 0, 0, 0, 0, 0, 0, 0, 0, 51, 127, 255},
  {127, 127, 255, 255, 127, 0, 0, 0, 0, 0, 0, 0, 127, 255, 255, 127},
  {0, 0, 51, 255, 255, 51, 0, 0, 0, 0, 0, 51, 255, 255, 51, 0},
  {0, 0, 0, 51, 255, 255, 51, 0, 0, 0, 51, 255, 255, 51, 0, 0},
  {0, 0, 0, 0, 127, 255, 255, 127, 51, 127, 255, 255, 127, 0, 0, 0},
  {0, 0, 0, 0, 0, 51, 127, 255, 255, 255, 127, 51, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 25, 127, 255, 127, 25, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};

/*
 * Aurora: https://github.com/pixelmatix/aurora
 * Copyright (c) 2014 Jason Coon
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of
 * this software and associated documentation files (the "Software"), to deal in
 * the Software without restriction, including without limitation the rights to
 * use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of
 * the Software, and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS
 * FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

static uint8_t matrixWaveBrightness(uint16_t x, uint16_t y) {
  const uint8_t left = x >> 8, right = (left + 1) & 15;
  const uint8_t top = y >> 8, bottom = min(15, top + 1);
  const uint8_t first = lerp8by8(pgm_read_byte(&MATRIX_WAVE_MASK[top][left]),
                                pgm_read_byte(&MATRIX_WAVE_MASK[top][right]), uint8_t(x));
  const uint8_t second = lerp8by8(pgm_read_byte(&MATRIX_WAVE_MASK[bottom][left]),
                                 pgm_read_byte(&MATRIX_WAVE_MASK[bottom][right]), uint8_t(x));
  return lerp8by8(first, second, uint8_t(y));
}

// 97/98 «Цветная волна» (MC_MATRIX_COLOR_WAVE).
// Полноэкранная волна переливает красный, зелёный и синий.
// P1 — размах волны, P2 — толщина. Скорость меняет интервал кадров.
static void matrixColorWave() {
  static uint8_t frame;
  static uint8_t colorPhase;
  if (loadingFlag) {
    loadingFlag = false;
    frame = 0;
    colorPhase = 0;
  }
  const uint16_t shift = uint16_t(frame) * 64;
  frame = (frame + 1) % 64;
  colorPhase += 2;
  const uint16_t height = max(1, pHEIGHT - 1);
  const int16_t size = map8(getEffectScaleParamValue(MC_MATRIX_COLOR_WAVE), 24, 176);
  const int16_t thickness = map8(getEffectScaleParamValue2(MC_MATRIX_COLOR_WAVE), 36, 216);
  for (int16_t x = 0; x < pWIDTH; ++x) {
    const uint16_t sourceX = (uint32_t(x) * 4096 / pWIDTH + shift) & 4095;
    const int16_t maskCenter = 1280 + min(sourceX, uint16_t(4096 - sourceX)) * 3 / 4;
    const int16_t center = 1920 + (maskCenter - 1920) * size / 100;
    for (int16_t y = 0; y < pHEIGHT; ++y) {
      const int32_t sourceY = maskCenter + (int32_t(y) * 3840 / height - center) * 126 / thickness;
      const uint8_t hue = colorPhase + (uint32_t(x) * 192 / pWIDTH) + (uint32_t(y) * 48 / height);
      CRGB color = CHSV(hue, 255, 255);
      color.nscale8(sourceY >= 0 && sourceY <= 3840 ? matrixWaveBrightness(sourceX, sourceY) : 0);
      drawPixelXY(x, pHEIGHT - 1 - y, color);
    }
  }
}

// 98/99 «Волна Aurora» (MC_MATRIX_AURORA_WAVE).
// Одна или две зеркальные цветные волны с мягким следом.
// Скорость меняет интервал кадров; ориентация и число волн выбираются при запуске.
static void matrixAuroraWave() {
  static uint8_t rotation, waves, phase;
  if (loadingFlag) {
    loadingFlag = false;
    FastLED.clear();
    rotation = random8(4);
    waves = random8(1, 3);
    phase = 0;
  }
  const bool horizontal = (rotation & 1) == 0;
  const int16_t length = horizontal ? pWIDTH : pHEIGHT;
  const int16_t across = horizontal ? pHEIGHT : pWIDTH;
  const int16_t travel = rotation < 2 ? phase : -int16_t(phase);
  for (int16_t along = 0; along < length; ++along) {
    const int16_t offset = int32_t(along) * 64 / length;
    const int16_t cross = uint16_t(quadwave8(offset + travel)) * across >> 8;
    const CRGB color = ColorFromPalette(RainbowColors_p, offset / 2 + phase);
    drawPixelXY(horizontal ? along : cross, horizontal ? cross : along, color);
    if (waves == 2) {
      const int16_t mirror = across - 1 - cross;
      drawPixelXY(horizontal ? along : mirror, horizontal ? mirror : along, color);
    }
  }
  fadeToBlackBy(leds, NUM_LEDS, 1);
  ++phase;
}

struct CardiogramVertex {
  uint8_t phase;
  int8_t amplitude;
};

// Relative amplitudes and timing of the P, QRS and T waves.
static const CardiogramVertex CARDIOGRAM_BEAT[] = {
  {0, 0}, {38, 0}, {55, 24}, {69, 0}, {88, 0}, {99, -13},
  {116, 100}, {139, -65}, {157, 0}, {181, 0}, {204, 21}, {228, 0}, {255, 0}
};

static void drawCardiogramSegment(float x0, float y0, float x1, float y1, float lastX) {
  if (x1 < 0 || x0 > lastX) return;
  if (x0 < 0) {
    y0 += (y1 - y0) * (-x0 / (x1 - x0));
    x0 = 0;
  }
  if (x1 > lastX) {
    y1 = y0 + (y1 - y0) * ((lastX - x0) / (x1 - x0));
    x1 = lastX;
  }

  const uint16_t steps = 1 + uint16_t(2 * max(x1 - x0, fabsf(y1 - y0)));
  for (uint16_t step = 0; step < steps; ++step) {
    const float fraction = float(step) / steps;
    const float x = x0 + (x1 - x0) * fraction;
    const float y = y0 + (y1 - y0) * fraction;
    if (y >= 0.65f) drawPixelXYF(x, y - 0.65f, CRGB(26, 0, 0));
    if (y + 0.65f < pHEIGHT) drawPixelXYF(x, y + 0.65f, CRGB(26, 0, 0));
    drawPixelXYF(x, y, CRGB(178, 45, 37));
  }
}

// 99/100 «Кардиограмма» (MC_MATRIX_CARDIOGRAM).
// По тёмной сетке непрерывно движется кривая ЭКГ. P2 задаёт направление.
// Скорость задаёт период удара через 520 + 5 × внутреннее значение скорости, мс.
static void matrixCardiogram() {
  static uint32_t previousFrame;
  static uint16_t beatTime;
  static bool autoRight;
  const uint16_t beatDuration = 520 + uint16_t(getEffectSpeedValue(MC_MATRIX_CARDIOGRAM)) * 5;
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    previousFrame = now;
    beatTime = 0;
    autoRight = random8(2) != 0;
  }
  beatTime = (beatTime + (now - previousFrame) % beatDuration) % beatDuration;
  previousFrame = now;

  FastLED.clear();
  for (int16_t y = 0; y < pHEIGHT; ++y) {
    for (int16_t x = 0; x < pWIDTH; ++x) {
      if (x % 3 == 0 || y % 3 == 0) drawPixelXY(x, y, CRGB(13, 1, 1));
    }
  }

  const float lastX = pWIDTH - 1;
  const float lastY = pHEIGHT - 1;
  const float baseline = lastY * 0.46f;
  const float heightScale = lastY * 0.0043f;
  const float beatWidth = max(4.0f, pWIDTH * 0.53f);
  const uint8_t direction = getEffectScaleParamValue2(MC_MATRIX_CARDIOGRAM);
  const bool right = direction == 1 || (direction == 2 && autoRight);
  const uint16_t phase = right && beatTime ? beatDuration - beatTime : beatTime;
  for (float start = -beatWidth * phase / beatDuration; start <= lastX; start += beatWidth) {
    for (uint8_t i = 1; i < sizeof(CARDIOGRAM_BEAT) / sizeof(CARDIOGRAM_BEAT[0]); ++i) {
      const auto &from = CARDIOGRAM_BEAT[i - 1], &to = CARDIOGRAM_BEAT[i];
      drawCardiogramSegment(start + beatWidth * from.phase / 255,
                            baseline + heightScale * from.amplitude,
                            start + beatWidth * to.phase / 255,
                            baseline + heightScale * to.amplitude, lastX);
    }
  }
}

// «Кардиограмма 2». Старый след гаснет в пяти пикселях перед лучом.
struct CardiogramPulse {
  float start, span, gain;
};

uint8_t panelMaxPulses() {
  return constrain(pWIDTH / 5, 1, 2);
}

uint8_t panelPulseMode(uint8_t density) {
  return density < 64 ? 1 : density < 192 ? 2 : 0;
}

struct CardiogramPass {
  uint16_t seed;
  uint8_t count;
  uint8_t singlePosition;
};

static CardiogramPulse getCardiogramPulse(const CardiogramPass &pass, uint8_t index) {
  uint32_t mix = uint32_t(pass.seed) * 0x85EBCA6BUL + uint32_t(index + 1) * 0x9E3779B9UL;
  mix ^= mix >> 16;
  mix *= 0x7FEB352DUL;
  mix ^= mix >> 15;
  const float gain = pass.seed ? 0.73f + ((mix >> 9) & 31) / 70.0f : 1.0f;
  if (pass.count == 1) {
    const float span = constrain(5.0f / (pWIDTH - 1), 0.42f, 1.0f);
    return {(1.0f - span) * pass.singlePosition / 255, span, gain};
  }
  const float span = 1.0f / pass.count;
  if (!pass.seed) return {index * span, span, gain};
  return {(index + (mix & 31) / 140.0f) * span,
          (0.67f + ((mix >> 5) & 15) / 130.0f) * span, gain};
}

static float drawCardiogramPass(const CardiogramPass &pass,
                               float start, float stop, uint8_t brightness) {
  const float baseline = (pHEIGHT - 1) * 0.46f, height = (pHEIGHT - 1) * 0.0040f;
  const float width = pWIDTH - 1;
  float headY = baseline;
  auto segment = [&](float x0, float y0, float x1, float y1) {
    const float lo = max(start, x0), hi = min(stop, x1);
    if (hi < lo || x1 <= x0) return;
    const float slope = (y1 - y0) / (x1 - x0);
    if (stop >= x0 && stop <= x1) headY = y0 + slope * (stop - x0);
    const uint16_t steps = 1 + uint16_t(2 * max(hi - lo, fabsf(slope * (hi - lo))));
    for (uint16_t j = 0; j <= steps; ++j) {
      const float x = lo + (hi - lo) * j / steps;
      const uint8_t strength = 105 + 115 * x / width;
      const uint8_t level = scale8_video(strength, brightness);
      drawPixelXYF(x, y0 + slope * (x - x0), CRGB(level, level / 6, 0));
    }
  };
  float last = 0;
  for (uint8_t n = 0; n < pass.count; ++n) {
    const auto pulse = getCardiogramPulse(pass, n);
    const float x = pulse.start * width, span = pulse.span * width;
    segment(last, baseline, x, baseline);
    for (uint8_t i = 1; i < sizeof(CARDIOGRAM_BEAT) / sizeof(CARDIOGRAM_BEAT[0]); ++i) {
      const auto &a = CARDIOGRAM_BEAT[i - 1], &b = CARDIOGRAM_BEAT[i];
      segment(x + span * a.phase / 255, baseline + height * pulse.gain * a.amplitude,
              x + span * b.phase / 255, baseline + height * pulse.gain * b.amplitude);
    }
    last = x + span;
  }
  segment(last, baseline, width, baseline);
  return headY;
}

static void matrixCardiogramSweep() {
  static CardiogramPass current, previous;
  static uint32_t started;
  if (pWIDTH < 2 || pHEIGHT < 2) return;
  const uint32_t now = millis();
  const uint8_t flags = panelEffectFlags();
  const uint8_t mode = panelPulseMode(getEffectScaleParamValue(MC_CARDIOGRAM_SWEEP));
  const uint32_t duration = 850 + uint32_t(getEffectSpeedValue(MC_CARDIOGRAM_SWEEP)) * 14;
  const uint32_t pause = 1000UL * cardiogramPauseSeconds(CARDIOGRAM_PAUSE_ADDR);
  const uint32_t cycle = duration + pause;
  uint32_t elapsed = now - started;
  if (loadingFlag || elapsed >= cycle) {
    previous = loadingFlag ? CardiogramPass{} : current;
    elapsed = loadingFlag ? 0 : elapsed % cycle;
    loadingFlag = false;
    started = now - elapsed;
    const uint8_t maximum = panelMaxPulses();
    current.count = mode ? min(mode, maximum) : random8(1, maximum + 1);
    if (current.count == 1) current.singlePosition = random8();
    current.seed = flags & ECG_RANDOM ? random16(1, 65535) : 0;
  }
  const uint8_t brightness = 255;
  FastLED.clear();
  const float width = pWIDTH - 1;
  const float head = width * min(elapsed, duration) / duration;
  constexpr float fadeWidth = 5.0f;
  if (previous.count && head < width) {
    const uint8_t firstColumn = uint8_t(head);
    drawCardiogramPass(previous, firstColumn, width, brightness);
    for (uint8_t x = firstColumn; x < pWIDTH && x < head + fadeWidth; ++x) {
      const uint8_t level = 255 * max(0.0f, x - head) / fadeWidth;
      for (uint8_t y = 0; y < pHEIGHT; ++y) {
        CRGB pixel = getPixColorXY(x, y);
        pixel.nscale8(level);
        drawPixelXY(x, y, pixel);
      }
    }
  }
  if (!(flags & ECG_GRID_OFF)) {
    CRGB grid = panelExtraColor(ECG_GRID_RGB, 0xFF1800);
    grid.nscale8_video(min(getEffectScaleParamValue2(MC_CARDIOGRAM_SWEEP), ECG_GRID_MAX));
    grid.nscale8_video(brightness);
    for (uint8_t y = 0; y < pHEIGHT; ++y) {
      for (uint8_t x = 0; x < pWIDTH; ++x) {
        if (x % 3 == 0 || y % 3 == 0) {
          CRGB pixel = getPixColorXY(x, y);
          drawPixelXY(x, y, pixel += grid);
        }
      }
    }
  }
  const float headY = drawCardiogramPass(current, 0, head, brightness);
  if (elapsed < duration) drawPixelXYF(head, headY, CRGB(brightness, brightness / 2, brightness / 3));
}

// «Кардиограмма 3» — исходная анимация из v1.16.23.
static void matrixCardiogramLegacy() {
  static uint32_t cycleStarted;
  static bool previousTrace;
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    cycleStarted = now;
    previousTrace = false;
  }
  if (pWIDTH < 1 || pHEIGHT < 1) return;
  const uint32_t sweepDuration = 850 + uint32_t(getEffectSpeedValue(MC_CARDIOGRAM_LEGACY)) * 14;
  const uint32_t cycleDuration = sweepDuration + 1000UL * cardiogramPauseSeconds(CARDIOGRAM_LEGACY_PAUSE_ADDR);
  uint32_t elapsed = now - cycleStarted;
  if (elapsed >= cycleDuration) {
    previousTrace = true;
    elapsed %= cycleDuration;
    cycleStarted = now - elapsed;
  }

  const uint8_t brightness = 255;
  const uint8_t grid = scale8_video(map8(getEffectScaleParamValue2(MC_CARDIOGRAM_LEGACY), 8, 48), brightness);
  FastLED.clear();
  for (int16_t y = 0; y < pHEIGHT; ++y) {
    for (int16_t x = 0; x < pWIDTH; ++x) {
      if (x % 3 == 0 || y % 3 == 0) drawPixelXY(x, y, CRGB(grid, grid / 12, 0));
    }
  }

  const float lastX = pWIDTH - 1;
  const float lastY = pHEIGHT - 1;
  const float trail = max(1.0f, lastX * (0.25f + getEffectScaleParamValue(MC_CARDIOGRAM_LEGACY) / 340.0f));
  const float baseline = lastY * 0.46f, heightScale = lastY * 0.0043f;
  const float beatWidth = max(4.0f, lastX / 2.0f);
  const auto drawTrace = [&](float head, uint8_t level, bool showBeam) {
    const float tail = max(0.0f, head - trail);
    float headY = baseline;
    for (float start = 0; start <= head; start += beatWidth) {
      for (uint8_t i = 1; i < sizeof(CARDIOGRAM_BEAT) / sizeof(CARDIOGRAM_BEAT[0]); ++i) {
        const auto &from = CARDIOGRAM_BEAT[i - 1], &to = CARDIOGRAM_BEAT[i];
        const float x0 = start + beatWidth * from.phase / 255.0f;
        const float x1 = start + beatWidth * to.phase / 255.0f;
        if (x1 < tail || x0 > head || x1 <= x0) continue;
        const float lo = max(tail, x0), hi = min(head, x1);
        const float y0 = baseline + heightScale * from.amplitude;
        const float rise = heightScale * (to.amplitude - from.amplitude) / (x1 - x0);
        if (head <= x1) headY = y0 + rise * (head - x0);
        const uint16_t steps = 1 + uint16_t(2 * max(hi - lo, fabsf(rise * (hi - lo))));
        for (uint16_t step = 0; step < steps; ++step) {
          const float x = lo + (hi - lo) * step / steps;
          const float y = y0 + rise * (x - x0);
          const uint8_t fade = uint8_t(220.0f * (1.0f - (head - x) / trail));
          const uint8_t intensity = scale8_video(fade, level);
          drawPixelXYF(x, y, CRGB(intensity, intensity / 6, 0));
        }
      }
    }
    if (showBeam) drawPixelXYF(head, headY, CRGB(level, level / 2, level / 3));
  };

  const uint32_t fadeDuration = min(650UL, static_cast<unsigned long>(sweepDuration / 2));
  if (previousTrace && elapsed < fadeDuration) {
    drawTrace(lastX, uint32_t(brightness) * (fadeDuration - elapsed) / fadeDuration, false);
  }
  drawTrace(lastX * min(elapsed, sweepDuration) / sweepDuration, brightness, elapsed < sweepDuration);
}
