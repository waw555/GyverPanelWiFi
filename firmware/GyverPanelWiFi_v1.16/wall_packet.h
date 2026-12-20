#pragma once
#include <stddef.h>
#include <stdint.h>

namespace wallwire {
constexpr uint16_t port = 39771;
constexpr size_t headerSize = 17;
constexpr uint8_t state = 1, ack = 2;
constexpr uint8_t solo = 0, frame = 1, dark = 2, mirror = 3;
constexpr uint8_t textEffect = 255;
constexpr size_t mirrorFields = 5, maxTextBytes = 192;

struct Header {
  uint8_t type, kind, effect, width, height, brightness;
  uint32_t session, sequence;
};

inline void put32(uint8_t *bytes, uint32_t value) {
  for (uint8_t i = 0; i < 4; ++i) bytes[i] = value >> (24 - 8 * i);
}

inline uint32_t get32(const uint8_t *bytes) {
  return uint32_t(bytes[0]) << 24 | uint32_t(bytes[1]) << 16 | uint32_t(bytes[2]) << 8 | bytes[3];
}

inline void encode(uint8_t *bytes, const Header &h) {
  bytes[0] = 'G';
  bytes[1] = 'W';
  bytes[2] = 1;
  bytes[3] = h.type;
  bytes[4] = h.kind;
  bytes[5] = h.effect;
  bytes[6] = h.width;
  bytes[7] = h.height;
  bytes[8] = h.brightness;
  put32(bytes + 9, h.session);
  put32(bytes + 13, h.sequence);
}

inline bool decode(const uint8_t *bytes, size_t size, Header &h) {
  if (size < headerSize || bytes[0] != 'G' || bytes[1] != 'W' || bytes[2] != 1) return false;
  h = {bytes[3], bytes[4], bytes[5], bytes[6], bytes[7], bytes[8], get32(bytes + 9), get32(bytes + 13)};
  if (!h.session || h.kind > mirror || (h.type != state && h.type != ack)) return false;
  if (h.kind == frame ? (!h.width || !h.height) : (h.width || h.height)) return false;
  if (h.type == state && h.kind == mirror) {
    const size_t textBytes = size - headerSize;
    return h.effect == textEffect ? textBytes > mirrorFields && textBytes <= mirrorFields + maxTextBytes :
                                    textBytes == mirrorFields;
  }
  const size_t payload = h.type == state && h.kind == frame ? size_t(h.width) * h.height * 3 : 0;
  return size == headerSize + payload;
}

inline bool newer(uint32_t candidate, uint32_t previous) {
  return candidate != previous && candidate - previous < 0x80000000UL;
}
}
