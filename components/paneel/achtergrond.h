#pragma once
// Rekent de achtergronden van Lampen en het kleurveld uit, punt voor punt. Als plaatje kostten ze samen 307 kB.
#include <cstdint>
#include "paneel.h"

namespace paneel {

/// Rood, groen en blauw (0 tot 1) naar een schermpunt (RGB565), met een vast rooster tegen strepen in het verloop.
inline uint16_t punt(int x, int y, float r, float g, float b) {
  static constexpr uint8_t ROOSTER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  const float d = (ROOSTER[y & 3][x & 3] + 0.5f) / 16;
  return std::min(31, (int) (r * 31 + d)) << 11 | std::min(63, (int) (g * 63 + d)) << 5 | std::min(31, (int) (b * 31 + d));
}

/// linear-gradient(35deg, #9100a8, #e6009c 38%, #ff147e 56%, #fb6a50 78%, #cf8a25) uit voorbeeld/index.html
inline uint16_t punt_lampen(int x, int y) {
  struct Stop { float plek, r, g, b; };
  static constexpr Stop S[] = {{0, 0x91, 0x00, 0xA8}, {0.38f, 0xE6, 0x00, 0x9C}, {0.56f, 0xFF, 0x14, 0x7E}, {0.78f, 0xFB, 0x6A, 0x50}, {1, 0xCF, 0x8A, 0x25}};
  constexpr float SIN = 0.57357644f, COS = 0.81915204f, LANG = BREED * SIN + HOOG * COS;
  const float p = std::clamp(((x + 0.5f - BREED / 2) * SIN - (y + 0.5f - HOOG / 2) * COS) / LANG + 0.5f, 0.0f, 1.0f);
  int i = 0;
  while (i < 3 && p > S[i + 1].plek) i++;
  const Stop &a = S[i], &b = S[i + 1];
  const float f = (p - a.plek) / (b.plek - a.plek) / 255, e = 1.0f / 255 - f;
  return punt(x, y, a.r * e + b.r * f, a.g * e + b.g * f, a.b * e + b.b * f);
}

/// Zelfde veld als kleur(), maar met een benaderde hoek (hooguit 0,3 graad ernaast): dit gebeurt 76.800 keer per beeld.
inline uint16_t punt_kleurveld(int x, int y) {
  const float dx = x + 0.5f - BREED / 2, dy = HOOG / 2 - y - 0.5f, ax = std::fabs(dx), ay = std::fabs(dy);
  const float z = std::min(ax, ay) / std::max(ax, ay);     // nooit delen door nul: het midden ligt tussen vier punten
  float h = z * (0.9724f - 0.1919f * z * z) * (3 / PI);    // tint van 0 tot 6
  if (ax > ay) h = 1.5f - h;
  if (dy < 0) h = 3 - h;
  if (dx < 0) h = 6 - h;
  const float s = std::min(1.0f, std::sqrt(dx * dx + dy * dy) / 124);
  auto k = [&](float n) {
    const float a = n + h >= 6 ? n + h - 6 : n + h;
    return 1 - s * std::clamp(std::min(a, 4 - a), 0.0f, 1.0f);
  };
  return punt(x, y, k(5), k(3), k(1));
}

}  // namespace paneel
