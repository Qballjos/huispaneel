#pragma once
// Albumhoes in weinig geheugen: helderheid per punt, kleur per vier bij vier punten. 200x200 kost zo 45 kB in plaats van 80.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <new>

namespace esphome::homey {

class Hoes {
 public:
  static constexpr size_t bytes(int n) { return n * n + 2 * (n / 4) * (n / 4); }
  /// n: breedte en hoogte, deelbaar door 4. Leeg als er geen geheugen is.
  static std::shared_ptr<Hoes> maak(int n) {
    std::unique_ptr<uint8_t[]> d(new (std::nothrow) uint8_t[bytes(n)]());
    if (!d) return nullptr;
    auto h = std::make_shared<Hoes>();
    h->n_ = n;
    h->d_ = std::move(d);
    return h;
  }

  /// Een uitgepakt blokje van een plaatje van b bij h punten, 3 bytes per punt. Niet vierkant: het midden telt.
  void blok(int links, int boven, int rechts, int onder, const uint8_t *rgb, int b, int h) {
    const int kort = std::min(b, h), x0 = (b - kort) / 2, y0 = (h - kort) / 2, n = this->n_;
    for (int y = boven - y0; y <= onder - y0; y++)
      for (int x = links - x0; x <= rechts - x0; x++, rgb += 3) {
        if (x < 0 || y < 0 || x >= kort || y >= kort) continue;
        const int r = rgb[0], g = rgb[1], bl = rgb[2];
        const uint8_t licht = (77 * r + 150 * g + 29 * bl + 128) >> 8;
        const uint8_t cb = 128 + (-43 * r - 85 * g + 128 * bl) / 256, cr = 128 + (128 * r - 107 * g - 21 * bl) / 256;
        for (int v = y * n / kort, v1 = std::max(v + 1, (y + 1) * n / kort); v < v1; v++)
          for (int u = x * n / kort, u1 = std::max(u + 1, (x + 1) * n / kort); u < u1; u++) {
            this->d_[v * n + u] = licht;
            uint8_t *k = &this->d_[n * n + 2 * ((v / 4) * (n / 4) + u / 4)];
            k[0] = cb;
            k[1] = cr;
          }
      }
  }

  struct Kleur { float r, g, b; };  // 0 tot 1
  /// Punt van de hoes als die op zijde bij zijde punten wordt getoond.
  Kleur punt(int x, int y, int zijde) const {
    const int n = this->n_, u = x * n / zijde, v = y * n / zijde, m = n / 4;
    // Kleur vloeiend tussen de blokjes, anders zie je ze
    const int ku = std::max(0, 2 * u - 3), kv = std::max(0, 2 * v - 3);
    const int a = std::min(ku / 8, m - 1), b = std::min(a + 1, m - 1), c = std::min(kv / 8, m - 1), d = std::min(c + 1, m - 1);
    const int fu = ku % 8, fv = kv % 8;
    const uint8_t *k = &this->d_[n * n];
    auto kleur = [&](int i) {
      return ((k[2 * (c * m + a) + i] * (8 - fu) + k[2 * (c * m + b) + i] * fu) * (8 - fv) +
              (k[2 * (d * m + a) + i] * (8 - fu) + k[2 * (d * m + b) + i] * fu) * fv) / 64.0f - 128;
    };
    const float l = this->d_[v * n + u], cb = kleur(0), cr = kleur(1);
    auto klem = [](float w) { return std::clamp(w / 255, 0.0f, 1.0f); };
    return {klem(l + 1.402f * cr), klem(l - 0.344f * cb - 0.714f * cr), klem(l + 1.772f * cb)};
  }

 protected:
  int n_ = 0;
  std::unique_ptr<uint8_t[]> d_;
};

}  // namespace esphome::homey
