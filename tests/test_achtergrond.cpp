#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "../components/paneel/achtergrond.h"
using namespace paneel;

// Kleur van een schermpunt, 0 tot 255; het rooster tegen strepen mag een stap schelen
static bool lijkt(uint16_t p, int r, int g, int b, int marge = 9) {
  return std::abs((p >> 11) * 255 / 31 - r) <= marge && std::abs((p >> 5 & 63) * 255 / 63 - g) <= marge && std::abs((p & 31) * 255 / 31 - b) <= marge;
}

int main() {
  // Portal-verloop: paars linksonder, goud rechtsboven
  assert(lijkt(punt_lampen(0, 319), 0x91, 0x00, 0xA8)); assert(lijkt(punt_lampen(239, 0), 0xCF, 0x8A, 0x25));
  // Kleurveld: wit in het midden, rood boven, en overal de kleur die een bolletje op die plek krijgt
  assert(lijkt(punt_kleurveld(120, 160), 255, 255, 255)); assert(lijkt(punt_kleurveld(120, 0), 255, 0, 0));
  for (int y = 0; y < 320; y++)
    for (int x = 0; x < 240; x++) {
      const HS c = kleur(x + 0.5f, y + 0.5f);
      auto k = [&](float n) {  // gewone omrekening van tint en verzadiging naar kleur
        const float a = std::fmod(n + c.h * 6, 6.0f);
        return (int) std::lround(255 * (1 - c.s * std::clamp(std::min(a, 4 - a), 0.0f, 1.0f)));
      };
      assert(lijkt(punt_kleurveld(x, y), k(5), k(3), k(1), 12));
    }
  puts("achtergrond: ok");
}
