#pragma once
// Lichtlijn langs de schermrand, getekend met LVGL. 
#include "lvgl.h"
#include "paneel.h"

namespace paneel {

struct Rand {
  enum Soort : uint8_t { GEEN, VERLOOP, RING };
  Soort soort = GEEN;
  float deel = 0;  // RING: welk deel van de rand vol is, 0 tot 1
  uint32_t kleur = 0xFFFFFF;
};

// Wat er nu getoond wordt. Globaal, want ESPHome-globals kennen deze soorten nog niet.
inline Rand rand_nu;
inline Huis huis_nu;

// Portal-verloop, zie UITERLIJK.md
inline lv_color_t portal_kleur(float x, float y) {
  const float d = std::clamp((x / BREED * 0.5f + (HOOG - y) / HOOG * 0.866f) / 1.366f, 0.0f, 1.0f);
  const lv_color_t roze = lv_color_hex(0xFF0046);
  // lv_color_mix: 255 is helemaal de eerste kleur
  return d < 0.55f ? lv_color_mix(roze, lv_color_hex(0xB801D4), (uint8_t) (d / 0.55f * 255))
                   : lv_color_mix(lv_color_hex(0xFF7F00), roze, (uint8_t) ((d - 0.55f) / 0.45f * 255));
}

inline void teken_rand(lv_event_t *e) {
  const auto *r = static_cast<const Rand *>(lv_event_get_user_data(e));
  if (r->soort == Rand::GEEN) return;
  // Zelfde lijn als schermrand(), in rechte stukken en bochten zodat de hoeken echt rond zijn.
  struct Stuk { float lang; int16_t x, y; int8_t dx, dy; int16_t hoek; };  // hoek -1: recht
  constexpr float STRAAL = 18, BOCHT = PI * STRAAL / 2;
  static const Stuk STUKKEN[] = {
      {50, 76, 312, -1, 0, -1},  {BOCHT, 26, 294, 0, 0, 90},  {268, 8, 294, 0, -1, -1}, {BOCHT, 26, 26, 0, 0, 180},
      {188, 26, 8, 1, 0, -1},    {BOCHT, 214, 26, 0, 0, 270}, {268, 232, 26, 0, 1, -1}, {BOCHT, 214, 294, 0, 0, 0},
      {50, 214, 312, -1, 0, -1}};
  constexpr float TOTAAL = 50 * 2 + 268 * 2 + 188 + 4 * BOCHT;
  lv_layer_t *laag = lv_event_get_layer(e);
  const lv_area_t &knip = laag->_clip_area;
  const bool verloop = r->soort == Rand::VERLOOP;
  const int breed = verloop ? 4 : 6;
  const float vol = std::clamp(r->deel, 0.0f, 1.0f) * TOTAAL;
  float begin = 0;
  for (const auto &s : STUKKEN) {
    const int n = (int) std::ceil(s.lang / 8);
    for (int i = 0; i < n; i++) {
      const float a = s.lang * i / n, b = s.lang * (i + 1) / n;
      auto plek = [&](float d) -> std::pair<float, float> {
        if (s.hoek < 0) return {s.x + s.dx * d, s.y + s.dy * d};
        const float h = s.hoek * PI / 180 + d / STRAAL;
        return {s.x + STRAAL * std::cos(h), s.y + STRAAL * std::sin(h)};
      };
      const auto [x1, y1] = plek(a);
      const auto [x2, y2] = plek(b);
      // Het scherm wordt in stroken getekend: sla over wat niet in deze strook valt.
      if (std::max(y1, y2) + 5 < knip.y1 || std::min(y1, y2) - 5 > knip.y2 ||
          std::max(x1, x2) + 5 < knip.x1 || std::min(x1, x2) - 5 > knip.x2)
        continue;
      const lv_color_t kleur = verloop ? portal_kleur(x1, y1)
                                       : lv_color_hex(begin + (a + b) / 2 <= vol ? r->kleur : 0x404040);
      if (s.hoek < 0) {
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.p1.x = std::lround(x1); d.p1.y = std::lround(y1);
        d.p2.x = std::lround(x2); d.p2.y = std::lround(y2);
        d.width = breed;
        d.round_start = d.round_end = 1;
        d.color = kleur;
        lv_draw_line(laag, &d);
      } else {
        lv_draw_arc_dsc_t d;
        lv_draw_arc_dsc_init(&d);
        d.center.x = s.x; d.center.y = s.y;
        d.radius = (uint16_t) STRAAL + breed / 2;  // LVGL meet tot de buitenkant
        d.width = breed;
        d.start_angle = s.hoek + 90 * i / n;
        d.end_angle = s.hoek + 90 * (i + 1) / n + 1;
        d.color = kleur;
        lv_draw_arc(laag, &d);
      }
    }
    begin += s.lang;
  }
}

}  // namespace paneel
