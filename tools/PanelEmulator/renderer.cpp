#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

// Minimal host adapter for the selected firmware routines.
struct CHSV {
    uint8_t hue, sat, val;
    CHSV(uint8_t h, uint8_t s, uint8_t v = 255) : hue(h), sat(s), val(v) {}
};

struct CRGB;
void hsv2rgb_rainbow(const CHSV&, CRGB&);

struct CRGB {
    uint8_t r = 0, g = 0, b = 0;
    CRGB() = default;
    CRGB(uint8_t red, uint8_t green, uint8_t blue) : r(red), g(green), b(blue) {}
    CRGB(const CHSV& hsv) { hsv2rgb_rainbow(hsv, *this); }
    CRGB& operator+=(CRGB color) {
        r = std::min(255, r + color.r);
        g = std::min(255, g + color.g);
        b = std::min(255, b + color.b);
        return *this;
    }
    void operator|=(CRGB color) {
        r = std::max(r, color.r);
        g = std::max(g, color.g);
        b = std::max(b, color.b);
    }
    static const CRGB White;
};

const CRGB CRGB::White(255, 255, 255);
static_assert(sizeof(CRGB) == 3);

uint8_t scale8(uint8_t value, uint8_t scale) { return value * (scale + 1u) >> 8; }
uint8_t scale8_video(uint8_t value, uint8_t scale) {
    return ((value * scale) >> 8) + (value != 0 && scale != 0);
}
#define FASTLED_SCALE8_FIXED 1
#define scale8_LEAVING_R1_DIRTY scale8
#define scale8_video_LEAVING_R1_DIRTY scale8_video
#define cleanup_R1() ((void)0)
#define FORCE_REFERENCE(value) ((void)(value))
#define LIB8STATIC static inline
#include "color.inc"
#include "wave.inc"
uint16_t rand16seed;
#include "random8.h"

using fract8 = uint8_t;
uint32_t clockMs = 0;
uint16_t NUM_LEDS;
CRGB* leds;
bool loadingFlag = true;

struct Interval {
    uint32_t previous = clockMs;
    uint32_t period;
    explicit Interval(uint32_t duration) : period(duration) {}
    explicit operator bool() {
        if (clockMs - previous < period) return false;
        previous = clockMs;
        return true;
    }
};
#define EVERY_N_MILLISECONDS(ms) if (static Interval interval{ms}; interval)

struct LedOutput {
    void clear() { std::fill_n(leds, NUM_LEDS, CRGB()); }
    void show() {}
    void delay(int) {}
} FastLED;

void delay(int) {}

void fill_rainbow(CRGB* dest, int count, uint8_t hue, uint8_t delta) {
    for (int i = 0; i < count; ++i, hue += delta) dest[i] = CHSV(hue, 240, 255);
}

void fadeToBlackBy(CRGB* dest, int count, uint8_t fade) {
    for (int i = 0; i < count; ++i) {
        dest[i].r = scale8(dest[i].r, 255 - fade);
        dest[i].g = scale8(dest[i].g, 255 - fade);
        dest[i].b = scale8(dest[i].b, 255 - fade);
    }
}

void fill_solid(CRGB* dest, int count, CRGB color) {
    if (count < 0 || dest < leds || dest > leds + NUM_LEDS || count > leds + NUM_LEDS - dest) {
        throw std::out_of_range("fill_solid: pixel range outside the LED buffer");
    }
    std::fill_n(dest, count, color);
}

uint16_t beatsin16(uint16_t bpm, uint16_t low, uint16_t high) {
    const uint16_t phase = (clockMs * (uint32_t(bpm) << 8) * 280) >> 16;
    const uint32_t wave = sin16_C(phase) + 32768;
    return low + ((wave * (uint32_t(high) - low + 1)) >> 16);
}

void addGlitter(fract8);
void fadeTowardColor(CRGB*, uint16_t, const CRGB&, uint8_t);
#define red r
#define green g
#define blue b
#include "effects.inc"
#undef red
#undef green
#undef blue

int main(int argc, char** argv) {
    if (argc != 7) return 2;
    NUM_LEDS = std::atoi(argv[2]);
    rand16seed = std::atoi(argv[3]);
    const int frames = std::atoi(argv[4]);
    const int step = std::atoi(argv[5]);
    const int offset = std::atoi(argv[6]);

    void (*effect)();
    switch (std::atoi(argv[1])) {
        case 48: effect = lightersRoutine2; break;
        case 51: effect = rainbow2Routine; break;
        case 52: effect = sinelonRoutine; break;
        case 53: effect = juggleRoutine; break;
        case 54: effect = rainbow3Routine; break;
        case 55: effect = confettiRoutine; break;
        case 56: effect = sinelone2Routine; break;
        default: return 2;
    }

    std::vector<CRGB> pixels(NUM_LEDS);
    leds = pixels.data();
    for (int frame = 0; frame < offset + frames; ++frame) {
        clockMs = uint32_t(frame) * step;
        try {
            effect();
        } catch (const std::out_of_range& error) {
            std::fprintf(stderr, "Frame %d: %s\n", frame, error.what());
            return 3;
        }
        if (frame >= offset && std::fwrite(leds, sizeof(CRGB), NUM_LEDS, stdout) != NUM_LEDS) return 1;
    }
}
