#pragma once

// The standalone sketches use a fixed-size LED buffer. These modes share
// one particle pool and draw in logical panel coordinates.
struct MatrixPoint {
  float x, y;

  MatrixPoint operator+(MatrixPoint b) const { return {x + b.x, y + b.y}; }
  MatrixPoint operator-(MatrixPoint b) const { return {x - b.x, y - b.y}; }
  MatrixPoint operator*(float scale) const { return {x * scale, y * scale}; }
  float squared() const { return x * x + y * y; }
};

struct MatrixParticle {
  MatrixPoint position, velocity;
  uint8_t hue, life;
};

static const uint8_t MATRIX_PARTICLES = 24;
static MatrixParticle matrixParticles[MATRIX_PARTICLES];
static MatrixPoint matrixTargets[2];
static CRGBPalette16 matrixPalette;
static uint32_t matrixStart;
static uint32_t matrixEpoch;
static float matrixCohesion, matrixAlignment, matrixSeparation;
static float matrixAttractorStrength[2];

static const TProgmemRGBPalette16 MATRIX_MAGMA_BACKGROUND FL_PROGMEM = {
  CRGB::Black, 0x0f001a, 0x1e0034, 0x2d004e, 0x3c0068, CRGB::Indigo,
  CRGB::Indigo, CRGB::Indigo, CRGB::Indigo, CRGB::Indigo, CRGB::Indigo,
  0x3c0084, 0x2d0086, 0x1e0087, 0x0f0089, CRGB::DarkBlue
};
static const TProgmemRGBPalette16 MATRIX_MAGMA_LEAPERS FL_PROGMEM = {
  CRGB::Black, 0x001a00, 0x003300, 0x004d00, 0x006600, CRGB::Green,
  0x239909, 0x45b313, 0x68cc1c, 0x8ae626, CRGB::GreenYellow, 0x94f530,
  0x7ceb30, 0x63e131, 0x4bd731, CRGB::LimeGreen
};

static float matrixRandom(float extent) {
  return random16(1024) * (extent / 1024.0f);
}

static MatrixPoint matrixRandomPoint(MatrixPoint extent) {
  return {matrixRandom(extent.x), matrixRandom(extent.y)};
}

static MatrixPoint matrixDirection(uint8_t phase) {
  return {(cos8(phase) - 128) / 128.0f, (sin8(phase) - 128) / 128.0f};
}

static void matrixPlot(MatrixPoint pos, CRGB color) {
  if (pos.x >= 0 && pos.x < pWIDTH && pos.y >= 0 && pos.y < pHEIGHT) {
    drawPixelXYF(pos.x, pos.y, color);
  }
}

static void matrixWrap(float &position, float extent) {
  if (position < 0) position += extent;
  if (position >= extent) position -= extent;
}

static void matrixBounce(float &position, float &velocity, float limit, float restitution) {
  if (position < 0 || position > limit) {
    position = constrain(position, 0.0f, limit);
    velocity *= -restitution;
  }
}

static bool matrixHasViewport(uint8_t mode) {
  return mode == MC_MATRIX_BOID_VIEW || mode == MC_MATRIX_PALETTE_GRAVITY ||
         mode == MC_MATRIX_PALETTE_FLOCK;
}

static void matrixSelectPalette(uint8_t mode, uint32_t epoch) {
  // 78/79 «Стая с притяжением» (MC_MATRIX_ATTRACT).
  // Стая частиц притягивается к движущейся цели.
  // Скорость меняет частоту расчёта; количество частиц и силы заданы в коде.
  if (mode == MC_MATRIX_ATTRACT) matrixPalette = CloudColors_p;
  else if (mode == MC_MATRIX_BUBBLES) matrixPalette = OceanColors_p;
  else if (mode == MC_MATRIX_COLOR_BUBBLES) matrixPalette = RainbowColors_p;
  else if (mode == MC_MATRIX_MAGMA) matrixPalette = MATRIX_MAGMA_LEAPERS;
  else if (mode == MC_MATRIX_GRAVITY_BALLS) matrixPalette = PartyColors_p;
  else if (mode == MC_MATRIX_BOID_VIEW) matrixPalette = RainbowColors_p;
  else if (mode == MC_MATRIX_DUAL_ATTRACT || mode == MC_MATRIX_INVERSE_FLOCK ||
           mode == MC_MATRIX_FLOW_FIELD) matrixPalette = ForestColors_p;
  else {
    switch (epoch % 5) {
      case 0: matrixPalette = PartyColors_p; break;
      case 1: matrixPalette = OceanColors_p; break;
      case 2: matrixPalette = HeatColors_p; break;
      case 3: matrixPalette = ForestColors_p; break;
      case 4: matrixPalette = RainbowColors_p; break;
    }
  }
}

static void matrixResetParticle(MatrixParticle &particle, MatrixPoint extent, uint8_t mode) {
  particle.position = matrixRandomPoint(extent);
  particle.velocity = matrixDirection(random8()) * (0.25f + matrixRandom(0.65f));
  particle.hue = random8();
  particle.life = random8(35, 115);
  if (mode == MC_MATRIX_FLOW_FIELD || mode == MC_MATRIX_BUBBLES || mode == MC_MATRIX_COLOR_BUBBLES || mode == MC_MATRIX_MAGMA) {
    particle.position.y = 0;
    particle.velocity.y = 0.22f + matrixRandom(0.75f);
  }
}

static MatrixPoint matrixAttraction(MatrixPoint position, MatrixPoint target, float strength) {
  const MatrixPoint delta = target - position;
  return delta * (strength / (2.0f + delta.squared()));
}

// Compare against the previous frame, so particle order does not bias the flock.
static MatrixPoint matrixFlockForce(uint8_t index, const MatrixParticle *previous, uint8_t count,
                                   MatrixPoint extent) {
  MatrixPoint nearby = {}, matching = {}, separation = {};
  uint8_t neighbors = 0;
  for (uint8_t other = 0; other < count; ++other) {
    if (other == index) continue;
    MatrixPoint delta = previous[other].position - previous[index].position;
    if (fabsf(delta.x) > extent.x * 0.5f) delta.x += delta.x < 0 ? extent.x : -extent.x;
    if (fabsf(delta.y) > extent.y * 0.5f) delta.y += delta.y < 0 ? extent.y : -extent.y;
    const float distance = delta.squared();
    if (distance >= 36) continue;
    nearby = nearby + delta;
    matching = matching + previous[other].velocity;
    if (distance < 6.25f) separation = separation - delta * (1.0f / (0.3f + distance));
    ++neighbors;
  }
  if (!neighbors) return {};
  const float inverse = 1.0f / neighbors;
  return nearby * (inverse * matrixCohesion) +
         (matching * inverse - previous[index].velocity) * matrixAlignment +
         separation * matrixSeparation;
}

static void matrixWaveFrame(uint8_t mode, uint32_t elapsed, MatrixPoint center, bool entering) {
  static uint16_t spiralPhase;
  const uint8_t phase = mode == MC_MATRIX_SWIRLING ? spiralPhase >> 5 : elapsed / 24;
  if (mode == MC_MATRIX_SWIRLING) {
    if (elapsed < 25) spiralPhase = 0;
    spiralPhase += map8(255 - getEffectSpeedValue(mode), 8, 40);
  }
  // «Спираль»: P2 задаёт направление, в режиме «Авто» оно выбирается при входе.
  if (mode == MC_MATRIX_SPIRAL_ORBITS) {
    static uint32_t lastTick;
    static uint16_t rotation;
    static bool autoReverse;
    if (entering) {
      lastTick = 0;
      rotation = 0;
      autoReverse = random8(2) != 0;
    }
    const uint8_t modeDirection = getEffectScaleParamValue2(mode);
    const bool reverse = modeDirection == 1 || (modeDirection == 2 && autoReverse);
    const uint32_t tick = elapsed / 16;
    const uint16_t speed = 255 - getEffectSpeedValue(mode);
    // Keep the minimum and move the former maximum (320) to the slider midpoint.
    const uint16_t step = speed <= 128 ? 42 + speed * 278 / 128
                                       : 320 + (speed - 128) * 320 / 127;
    const uint16_t advance = (tick - lastTick) * step;
    lastTick = tick;
    rotation = reverse ? rotation - advance : rotation + advance;
    FastLED.clear();
    const float radius = min(center.x, center.y);
    for (float ring = 0; ring <= radius; ring += 0.125f) {
      const uint16_t angle = rotation + uint32_t(ring * 114688.0f / max(radius, 1.0f));
      const MatrixPoint direction = {sin16(angle) / 32768.0f, cos16(angle) / 32768.0f};
      matrixPlot(center + direction * ring, ColorFromPalette(PartyColors_p, uint8_t(ring * 27)));
    }
    return;
  }
  // «Орбитальные частицы» движутся по орбитам вокруг центра.
  if (mode == MC_MATRIX_ORBITS) {
    FastLED.clear();
    const float radius = min(center.x, center.y);
    for (float ring = 0.75f; ring <= radius; ring += 0.25f) {
      const uint16_t angle = uint32_t((elapsed / 20 % 65536) * (radius + 1 - ring) * (65536.0f / 360.0f));
      MatrixPoint direction = {sin16(angle) / 32768.0f, cos16(angle) / 32768.0f};
      matrixPlot(center + direction * ring, ColorFromPalette(PartyColors_p, uint8_t(ring * 20 + elapsed / 400)));
    }
    return;
  }
  const int16_t waveX[3] = {beatsin8(9, 0, pWIDTH), beatsin8(12, 0, pWIDTH), beatsin8(16, 0, pWIDTH)};
  const int16_t waveY[3] = {beatsin8(11, 0, pHEIGHT), beatsin8(14, 0, pHEIGHT), beatsin8(13, 0, pHEIGHT)};
  const uint8_t wavePhase[3] = {uint8_t(elapsed / 32), uint8_t(elapsed / 24), uint8_t(elapsed / 16)};
  for (int16_t y = 0; y < pHEIGHT; ++y) {
    for (int16_t x = 0; x < pWIDTH; ++x) {
      CRGB color;
      // 83/84 «Искажение волн» (MC_MATRIX_DISTORTION).
      // Несколько волновых полей накладываются и искажают рисунок.
      // Скорость меняет частоту отрисовки; фазы вычисляются по прошедшему времени.
      if (mode == MC_MATRIX_DISTORTION) {
        for (uint8_t channel = 0; channel < 3; ++channel) {
          const int32_t dx = x - waveX[channel], dy = y - waveY[channel];
          const uint8_t a = wavePhase[channel], b = wavePhase[(channel + 1) % 3];
          const uint8_t warp = cos8(cos8(x * 8 + a) + cos8(y * 8 - b) + wavePhase[(channel + 2) % 3] + channel * 32) >> 1;
          const uint8_t value = cos8(warp + a - ((dx * dx + dy * dy) << 1));
          color[channel] = scale8_video(value, value);
        }
      // 94/95 «Волновая спираль» (MC_MATRIX_SWIRLING).
      // Цветовые волны складываются в закручивающуюся спираль.
      // Скорость меняет частоту отрисовки; фазы спирали идут по времени.
      } else if (mode == MC_MATRIX_SWIRLING) {
        const float dx = x - center.x, dy = y - center.y;
        const int angle = int(atan2f(dy, dx) * (128.0f / PI));
        const int radius = int(sqrtf(dx * dx + dy * dy) * 255 / pWIDTH);
        const uint8_t arms = 3;
        const uint8_t speed = 2;
        color = CHSV(phase + radius - 20, 255,
                     sin8(cos8(phase + angle * arms + radius) + phase * speed +
                          cos8(phase * speed - radius) + angle * arms * 2));
      }
      drawPixelXY(x, y, color);
    }
  }
}

static void matrixFlockFrame(uint8_t mode, uint32_t elapsed, MatrixPoint extent, MatrixPoint center) {
  // 85/86 «Стая в движущемся окне» (MC_MATRIX_BOID_VIEW).
  // Матрица показывает движущееся окно по более крупному полю стаи.
  // Скорость меняет шаг расчёта; размер поля и движение окна встроены.
  const bool viewport = matrixHasViewport(mode);
  // 86/87 «Обратная стая» (MC_MATRIX_INVERSE_FLOCK).
  // Частицы расходятся и снова собираются из-за изменяющихся коэффициентов стаи.
  // Скорость меняет частоту расчёта; силы меняются автоматически.
  const bool flock = viewport || mode == MC_MATRIX_INVERSE_FLOCK;
  // 84/85 «Два центра притяжения» (MC_MATRIX_DUAL_ATTRACT).
  // Два центра притягивают и разделяют стаю.
  // Скорость меняет частоту расчёта; положения целей пересчитываются автоматически.
  const bool dual = mode == MC_MATRIX_DUAL_ATTRACT || mode == MC_MATRIX_ROTATING_DUAL;
  const uint8_t count = flock ? 18 : MATRIX_PARTICLES;
  MatrixParticle previous[18];
  if (flock) memcpy(previous, matrixParticles, sizeof previous);

  MatrixPoint camera = {};
  if (viewport) {
    camera = {extent.x * sin8(elapsed / 38) / 256, extent.y * cos8(elapsed / 49) / 256};
  }
  MatrixPoint first = matrixTargets[0];
  // 79/80 «Взрыв стаи» (MC_MATRIX_EXPLOSION).
  // Стая периодически разлетается из центра матрицы.
  // Новый разлёт каждые 4,5 с; скорость меняет шаг расчёта частиц.
  if (mode == MC_MATRIX_EXPLOSION) {
    first = center + MatrixPoint{center.x * 0.7f * matrixDirection(elapsed / 30).x,
                                center.y * 0.7f * matrixDirection(elapsed / 41).y};
  } else if (!dual) {
    first = viewport ? camera + center : center;
    matrixWrap(first.x, extent.x);
    matrixWrap(first.y, extent.y);
  }
  for (uint8_t i = 0; i < count; ++i) {
    MatrixParticle &particle = matrixParticles[i];
    MatrixPoint acceleration = {};
    if (flock) acceleration = matrixFlockForce(i, previous, count, extent);
    // 87/88 «Поле потоков» (MC_MATRIX_FLOW_FIELD).
    // Поток направляет частицы по процедурному векторному полю.
    // Скорость меняет шаг симуляции, параметры поля встроены.
    if (mode == MC_MATRIX_FLOW_FIELD) {
      const uint8_t angle = inoise8(uint16_t(particle.position.x * 42), uint16_t(particle.position.y * 42), uint16_t(elapsed / 12));
      const MatrixPoint direction = matrixDirection(angle);
      particle.velocity = {direction.x * 0.56f, 0.17f + (direction.y + 1) * 0.29f};
    // 90/91 «Притяжение и палитры» (MC_MATRIX_PALETTE_GRAVITY).
    // Стая притягивается к цели, периодически меняя палитру.
    // Скорость влияет на шаг симуляции; палитры сменяются автоматически.
    } else if (dual || !flock || mode == MC_MATRIX_PALETTE_GRAVITY) {
      acceleration = acceleration + matrixAttraction(particle.position, first, matrixAttractorStrength[0]);
      if (dual) acceleration = acceleration + matrixAttraction(particle.position, matrixTargets[1], matrixAttractorStrength[1]);
    }
    particle.velocity = particle.velocity + acceleration;
    const float speedSquared = particle.velocity.squared();
    const float maxSpeed = mode == MC_MATRIX_INVERSE_FLOCK ? 1.18f : 0.85f;
    if (speedSquared > maxSpeed * maxSpeed) {
      particle.velocity = particle.velocity * (maxSpeed / sqrtf(speedSquared));
    }
    particle.position = particle.position + particle.velocity;
    if (mode == MC_MATRIX_FLOW_FIELD && particle.position.y >= extent.y) {
      matrixResetParticle(particle, extent, mode);
    }
    matrixWrap(particle.position.x, extent.x);
    matrixWrap(particle.position.y, extent.y);
    MatrixPoint screen = particle.position - camera;
    matrixWrap(screen.x, extent.x);
    matrixWrap(screen.y, extent.y);
    const uint8_t hue = particle.hue + elapsed / 95;
    matrixPlot(screen, ColorFromPalette(matrixPalette, hue, 235));
  }
}

static void matrixParticleFrame(uint8_t mode, uint32_t elapsed, MatrixPoint extent, MatrixPoint center) {
  const MatrixPoint orbit = matrixDirection(elapsed / 18);
  const MatrixPoint emitter = center + MatrixPoint{orbit.x * center.x * 0.62f, orbit.y * center.y * 0.62f};
  const bool fountain = mode == MC_MATRIX_BOID_FOUNTAIN;
  const bool magma = mode == MC_MATRIX_MAGMA;
  const bool bubbles = mode == MC_MATRIX_BUBBLES || mode == MC_MATRIX_COLOR_BUBBLES;
  const uint8_t count = mode == MC_MATRIX_GRAVITY_BALLS ? 8 : MATRIX_PARTICLES;

  if (magma) {
    for (int16_t y = 0; y < pHEIGHT; ++y) {
      for (int16_t x = 0; x < pWIDTH; ++x) {
        const uint8_t heat = qsub8(inoise8(x * 42, y * 31 + elapsed / 11, elapsed / 37), y * 150 / pHEIGHT);
        drawPixelXY(x, y, ColorFromPalette(MATRIX_MAGMA_BACKGROUND, heat, 180));
      }
    }
  }

  for (uint8_t i = 0; i < count; ++i) {
    MatrixParticle &particle = matrixParticles[i];
    if (mode == MC_MATRIX_GRAVITY_BALLS || (fountain && i < 4)) {
      if (!fountain) particle.velocity.y -= 0.095f;
      particle.position = particle.position + particle.velocity;
      matrixBounce(particle.position.x, particle.velocity.x, extent.x - 1, 1);
      matrixBounce(particle.position.y, particle.velocity.y, extent.y - 1, fountain ? 1 : 0.96f);
      if (!fountain && particle.position.y == 0 && particle.velocity.y < 0.45f) {
        particle.velocity.y = 0.65f + matrixRandom(0.55f);
      }
      matrixPlot(particle.position, ColorFromPalette(matrixPalette, particle.hue));
      continue;
    }

    if (!particle.life || particle.position.y < 0 || particle.position.y >= extent.y) {
      matrixResetParticle(particle, extent, mode);
      if (fountain || mode == MC_MATRIX_GRAVITY_SPARKS) {
        particle.position = fountain ? matrixParticles[i % 4].position : emitter;
        particle.life = random8(15, 44);
      }
      if (magma) particle.velocity.y = 0.7f + matrixRandom(0.95f);
    }

    if (bubbles) {
      const uint8_t noise = inoise8(particle.hue * 13, elapsed / 15 + particle.position.y * 21);
      particle.velocity.x = (noise - 128) / 128.0f * 0.35f;
    } else if (magma || fountain) {
      particle.velocity.y -= magma ? 0.085f : 0.045f;
    } else {
      particle.velocity.y -= 0.035f;
    }
    particle.position = particle.position + particle.velocity;
    if (particle.position.x < 0 || particle.position.x >= extent.x) {
      matrixBounce(particle.position.x, particle.velocity.x, extent.x - 1, 0.75f);
    }
    --particle.life;
    const uint8_t brightness = bubbles ? constrain(int(particle.position.y * 185 / extent.y) + 60, 60, 245)
                                      : qadd8(50, qmul8(particle.life, 5));
    const uint8_t hue = magma ? 125 + particle.hue / 2 : particle.hue;
    matrixPlot(particle.position, mode == MC_MATRIX_GRAVITY_SPARKS ? CRGB(CHSV(hue, 255, brightness))
                                                                  : ColorFromPalette(matrixPalette, hue, brightness));
  }
}

// «Огненный шар»: стягивание искр, вспышка и разлёт с затуханием.
static void matrixFireball(uint32_t elapsed, MatrixPoint center) {
  static uint32_t previousCycle = UINT32_MAX;
  const uint16_t duration = 2800 + uint16_t(getEffectSpeedValue(MC_MATRIX_GRAVITY_FIREBALL)) * 9;
  const uint32_t cycle = elapsed / duration;
  const uint16_t position = elapsed % duration;
  const float progress = float(position) / duration;
  if (!elapsed || cycle != previousCycle) {
    previousCycle = cycle;
    for (auto &particle : matrixParticles) {
      particle.velocity = matrixDirection(random8()) * (0.65f + matrixRandom(0.65f));
      particle.hue = random8(16, 105);
    }
  }
  fadeToBlackBy(leds, NUM_LEDS, 64);
  const auto ease = [](float t) {
    t = constrain(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
  };
  const float gather = ease(progress / 0.55f);
  const float burst = max(0.0f, (progress - 0.55f) / 0.45f);
  const float spread = 1.0f - 0.94f * gather + 1.35f * ease(burst);
  const float envelope = ease(progress / 0.12f) * (1.0f - ease(burst));
  const uint8_t light = uint8_t((170 + 85 * gather) * envelope);
  const uint8_t heat = 25 + uint8_t(45 * ease(burst / 0.22f));
  for (const auto &particle : matrixParticles) {
    const MatrixPoint spark = center + MatrixPoint{particle.velocity.x * center.x, particle.velocity.y * center.y} * spread;
    matrixPlot(spark, ColorFromPalette(HeatColors_p, particle.hue + heat, light));
  }
  if (burst > 0 && burst < 0.22f) {
    const uint8_t flash = uint8_t(255 * ease(burst / 0.06f) * (1.0f - ease((burst - 0.06f) / 0.16f)));
    matrixPlot(center, CRGB(flash, flash * 3 / 4, flash / 3));
  }
}

static void matrixEffectsRoutine(uint8_t mode) {
  const MatrixPoint extent = {float(pWIDTH), float(pHEIGHT)};
  if (extent.x < 1 || extent.y < 1) return;
  const MatrixPoint center = (extent - MatrixPoint{1, 1}) * 0.5f;
  const MatrixPoint domain = matrixHasViewport(mode) ? extent * 1.65f : extent;
  const uint32_t now = millis();
  const bool entering = loadingFlag;
  if (entering) {
    loadingFlag = false;
    FastLED.clear();
    matrixStart = now;
    matrixEpoch = UINT32_MAX;
    for (auto &particle : matrixParticles) matrixResetParticle(particle, domain, mode);
  }
  const uint32_t elapsed = now - matrixStart;
  if (mode == MC_MATRIX_GRAVITY_FIREBALL) {
    matrixFireball(elapsed, center);
    return;
  }
  if (mode == MC_MATRIX_DISTORTION || mode == MC_MATRIX_SWIRLING ||
      mode == MC_MATRIX_ORBITS || mode == MC_MATRIX_SPIRAL_ORBITS) {
    matrixWaveFrame(mode, elapsed, center, entering);
    return;
  }

  const uint32_t epoch = elapsed / (mode == MC_MATRIX_EXPLOSION ? 4500 : 8000);
  if (epoch != matrixEpoch) {
    matrixEpoch = epoch;
    matrixTargets[0] = matrixRandomPoint(domain);
    matrixTargets[1] = matrixRandomPoint(domain);
    matrixSelectPalette(mode, epoch);
    matrixAttractorStrength[0] = 0.72f;
    matrixAttractorStrength[1] = 0.72f;
    // 93/94 «Два центра со сменой палитр» (MC_MATRIX_ROTATING_DUAL).
    // Два меняющих силу центра притяжения ведут стаю со сменой палитр.
    // Скорость меняет шаг симуляции; силы и цвета пересчитываются автоматически.
    if (mode == MC_MATRIX_ROTATING_DUAL) {
      matrixAttractorStrength[0] = 0.3f + matrixRandom(1.0f);
      matrixAttractorStrength[1] = 0.3f + matrixRandom(1.0f);
    }
    // 91/92 «Стая со сменой палитр» (MC_MATRIX_PALETTE_FLOCK).
    // Стая меняет палитру и коэффициенты движения.
    // Скорость меняет частоту расчёта, параметры стаи обновляются по эпохам.
    const bool shifting = mode == MC_MATRIX_INVERSE_FLOCK || mode == MC_MATRIX_PALETTE_FLOCK ||
                          mode == MC_MATRIX_BOID_VIEW;
    matrixCohesion = shifting ? matrixRandom(0.056f) - 0.025f : 0.018f;
    matrixAlignment = shifting ? matrixRandom(0.26f) - 0.075f : 0.12f;
    matrixSeparation = 0.07f + matrixRandom(0.13f);
    if (mode == MC_MATRIX_EXPLOSION) {
      for (auto &particle : matrixParticles) {
        particle.position = center;
        particle.velocity = matrixDirection(random8()) * (0.45f + matrixRandom(0.6f));
      }
    }
  }

  fadeToBlackBy(leds, NUM_LEDS, mode == MC_MATRIX_GRAVITY_BALLS ? 56 : 33);
  switch (mode) {
    // 80/81 «Орбита искр» (MC_MATRIX_GRAVITY_SPARKS).
    // Искры движутся под действием притяжения и оставляют след.
    // Скорость меняет частоту расчёта, остальные коэффициенты встроены.
    case MC_MATRIX_GRAVITY_SPARKS:
    // 81/82 «Прыгающие шарики» (MC_MATRIX_GRAVITY_BALLS).
    // Шарики меняют направление при отскоках от границ.
    // Скорость меняет частоту расчёта; упругость и затухание заданы кодом.
    case MC_MATRIX_GRAVITY_BALLS:
    // 82/83 «Фонтан стаи» (MC_MATRIX_BOID_FOUNTAIN).
    // Частицы вылетают фонтаном и возвращаются под действием тяжести.
    // Скорость меняет шаг физики, источник и силы встроены.
    case MC_MATRIX_BOID_FOUNTAIN:
    // 89/90 «Пузырьки» (MC_MATRIX_BUBBLES).
    // Пузырьки поднимаются снизу вверх и появляются снова.
    // Скорость меняет шаг анимации. Плавучесть и цвета заданы алгоритмом.
    case MC_MATRIX_BUBBLES:
    case MC_MATRIX_COLOR_BUBBLES:
    // 96/97 «Брызги магмы» (MC_MATRIX_MAGMA).
    // Яркие брызги магмы поднимаются и осыпаются под тяжестью.
    // Скорость меняет шаг расчёта; число частиц и палитра встроены.
    case MC_MATRIX_MAGMA:
      matrixParticleFrame(mode, elapsed, extent, center);
      break;
    default:
      matrixFlockFrame(mode, elapsed, domain, center);
      break;
  }
}
