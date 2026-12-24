#undef NDEBUG
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>
#include "../components/homey/hoes.h"
using esphome::homey::Hoes;

static bool lijkt(Hoes::Kleur k, int r, int g, int b) {
  return std::fabs(k.r * 255 - r) < 6 && std::fabs(k.g * 255 - g) < 6 && std::fabs(k.b * 255 - b) < 6;
}
// Vier vlakken, aangeleverd in blokjes van 16 zoals een JPEG
static void vul(Hoes &h, int b, int hg) {
  const int kort = std::min(b, hg), x0 = (b - kort) / 2, y0 = (hg - kort) / 2;
  for (int y = 0; y < hg; y += 16)
    for (int x = 0; x < b; x += 16) {
      const int r = std::min(x + 15, b - 1), o = std::min(y + 15, hg - 1);
      std::vector<uint8_t> rgb;
      for (int v = y; v <= o; v++)
        for (int u = x; u <= r; u++) {
          const bool re = u - x0 >= kort / 2, on = v - y0 >= kort / 2, buiten = u < x0 || v < y0 || u >= x0 + kort || v >= y0 + kort;
          for (uint8_t c : {(uint8_t) (buiten ? 0 : re ? 20 : 230), (uint8_t) (buiten ? 255 : on ? 200 : 30), (uint8_t) (re && on ? 240 : 60)}) rgb.push_back(c);
        }
      h.blok(x, y, r, o, rgb.data(), b, hg);
    }
}

int main() {
  assert(Hoes::bytes(200) == 45000);
  for (auto [n, b, hg] : {std::array{200, 200, 200}, {200, 320, 320}, {200, 300, 200}, {200, 200, 250}, {100, 100, 100}, {200, 64, 64}, {100, 213, 213}}) {
    auto h = Hoes::maak(n);
    vul(*h, b, hg);
    for (int d : {3, 50, 90}) {
      assert(lijkt(h->punt(d, d, 200), 230, 30, 60)); assert(lijkt(h->punt(199 - d, d, 200), 20, 30, 60));
      assert(lijkt(h->punt(d, 199 - d, 200), 230, 200, 60)); assert(lijkt(h->punt(199 - d, 199 - d, 200), 20, 200, 240));
    }
  }
  puts("hoes: alle tests geslaagd");
}
