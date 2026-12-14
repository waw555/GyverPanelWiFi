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
// Скорость меняет интервал кадров; остальные параметры встроены.
static void matrixColorWave() {
  static uint8_t frame;
  static uint16_t colorPhase;
  if (loadingFlag) {
    loadingFlag = false;
    frame = 0;
    colorPhase = 0;
  }
  const uint16_t shift = (frame / 4) * 256;
  frame = (frame + 1) % 64;
  const uint16_t height = max(1, pHEIGHT - 1);
  for (int16_t x = 0; x < pWIDTH; ++x) {
    const uint16_t sourceX = (uint32_t(x) * 4096 / pWIDTH + shift) & 4095;
    for (int16_t y = 0; y < pHEIGHT; ++y) {
      const uint16_t sourceY = uint32_t(y) * 3840 / height;
      colorPhase = (colorPhase + 6) % 765;
      const uint8_t blendAmount = colorPhase % 255;
      CRGB color;
      switch (colorPhase / 255) {
        case 0: color = CRGB(blendAmount, 0, 255 - blendAmount); break;
        case 1: color = CRGB(255 - blendAmount, blendAmount, 0); break;
        default: color = CRGB(0, 255 - blendAmount, blendAmount); break;
      }
      color.nscale8(matrixWaveBrightness(sourceX, sourceY));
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
// По тёмной сетке непрерывно движется кривая ЭКГ.
// Скорость задаёт период удара через 520 + 5 × внутреннее значение скорости, мс.
static void matrixCardiogram() {
  static uint32_t previousFrame;
  static uint16_t beatTime;
  const uint16_t beatDuration = 520 + uint16_t(getEffectSpeedValue(MC_MATRIX_CARDIOGRAM)) * 5;
  const uint32_t now = millis();
  if (loadingFlag) {
    loadingFlag = false;
    previousFrame = now;
    beatTime = 0;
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
  for (float start = -beatWidth * beatTime / beatDuration; start <= lastX; start += beatWidth) {
    for (uint8_t i = 1; i < sizeof(CARDIOGRAM_BEAT) / sizeof(CARDIOGRAM_BEAT[0]); ++i) {
      const auto &from = CARDIOGRAM_BEAT[i - 1], &to = CARDIOGRAM_BEAT[i];
      drawCardiogramSegment(start + beatWidth * from.phase / 255,
                            baseline + heightScale * from.amplitude,
                            start + beatWidth * to.phase / 255,
                            baseline + heightScale * to.amplitude, lastX);
    }
  }
}

// «Кардиограмма 2». Новый проход постепенно заменяет предыдущую кривую.
struct CardiogramPulse {
  float start, span, gain;
};

uint8_t panelMaxPulses() {
  return constrain(pWIDTH / 5, 1, 3);
}

uint8_t panelPulseCount(uint8_t density) {
  return min(panelMaxPulses(), uint8_t(1 + (uint16_t(density) * 2 + 127) / 255));
}

static void prepareCardiogramPass(CardiogramPulse *pulses, uint8_t count, bool vary) {
  const float span = 1.0f / count;
  for (uint8_t i = 0; i < count; ++i) {
    const float delay = vary ? random8(24) / 100.0f : 0;
    const float length = vary ? 0.69f + random8(9) / 100.0f : 1;
    pulses[i] = {(i + delay) * span, length * span,
                 vary ? 0.72f + random8(52) / 100.0f : 1};
  }
}

static float drawCardiogramPass(const CardiogramPulse *pulses, uint8_t count,
                               float start, float stop, uint8_t brightness, bool current) {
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
      const uint8_t strength = 105 + 115 * max(0.0f, 1.0f - ((current ? stop : width) - x) / width);
      const uint8_t level = scale8_video(strength, brightness);
      drawPixelXYF(x, y0 + slope * (x - x0), CRGB(level, level / 6, 0));
    }
  };
  float last = 0;
  for (uint8_t n = 0; n < count; ++n) {
    const auto &pulse = pulses[n];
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
  static CardiogramPulse previous[3], current[3];
  static uint8_t previousCount, count;
  static uint32_t started;
  if (pWIDTH < 2 || pHEIGHT < 2) return;
  const uint32_t now = millis();
  const uint8_t flags = panelEffectFlags();
  const uint8_t requested = panelPulseCount(getEffectScaleParamValue(MC_CARDIOGRAM_SWEEP));
  const uint32_t duration = 850 + uint32_t(getEffectSpeedValue(MC_CARDIOGRAM_SWEEP)) * 14;
  const uint32_t cycle = duration + 1000UL * cardiogramPauseSeconds();
  if (loadingFlag) {
    loadingFlag = false;
    previousCount = 0;
    count = requested;
    prepareCardiogramPass(current, count, flags & ECG_RANDOM);
    started = now;
  }
  uint32_t elapsed = now - started;
  if (elapsed >= cycle) {
    elapsed %= cycle;
    started = now - elapsed;
    memcpy(previous, current, sizeof(previous));
    previousCount = count;
    count = requested;
    prepareCardiogramPass(current, count, flags & ECG_RANDOM);
  }
  const uint8_t brightness = getBrightnessCalculated(globalBrightness, getEffectContrastValue(MC_CARDIOGRAM_SWEEP));
  FastLED.clear();
  if (!(flags & ECG_GRID_OFF)) {
    CRGB grid = panelExtraColor(ECG_GRID_RGB, 0xFF1800);
    grid.nscale8_video(getEffectScaleParamValue2(MC_CARDIOGRAM_SWEEP));
    grid.nscale8_video(brightness);
    for (uint8_t y = 0; y < pHEIGHT; ++y) {
      for (uint8_t x = 0; x < pWIDTH; ++x) {
        if (x % 3 == 0 || y % 3 == 0) drawPixelXY(x, y, grid);
      }
    }
  }
  const float width = pWIDTH - 1;
  const float head = width * min(elapsed, duration) / duration;
  if (previousCount && head < width) {
    drawCardiogramPass(previous, previousCount, head, width, brightness, false);
  }
  const float headY = drawCardiogramPass(current, count, 0, head, brightness, true);
  if (elapsed < duration) drawPixelXYF(head, headY, CRGB(brightness, brightness / 2, brightness / 3));
}
