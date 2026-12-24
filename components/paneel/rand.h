#pragma once
// Lichtlijn langs de schermrand, getekend met LVGL. 
#include "lvgl.h"
#include "paneel.h"

namespace paneel {

struct Rand {
  enum Soort : uint8_t { GEEN, VERLOOP, RING, STREEPJES };
  Soort soort = GEEN;
  float van = 0, tot = 0;  // welk deel van de rand vol is, 0 tot 1; RING begint altijd bij 0
  uint32_t kleur = 0xFFFFFF;
  bool minuten = false;  // STREEPJES als klok: elk tiende streepje langer
  bool operator==(const Rand &r) const { return soort == r.soort && van == r.van && tot == r.tot && kleur == r.kleur && minuten == r.minuten; }
  bool vol(float plek) const { return plek >= van - 0.004f && plek <= tot + 0.004f && tot > 0; }
};

// Wat er nu getoond wordt. Globaal, want ESPHome-globals kennen deze soorten nog niet.
inline Rand rand_nu;
inline Huis huis_nu;

// Portal-verloop, zie UITERLIJK.md
inline Verloop verloop_nu;
inline lv_color_t portal_kleur(float x, float y) {
  const float d = verloop_nu.deel(x, y);
  const lv_color_t roze = lv_color_hex(0xFF0046);
  // lv_color_mix: 255 is helemaal de eerste kleur
  return d < 0.55f ? lv_color_mix(roze, lv_color_hex(0xB801D4), (uint8_t) (d / 0.55f * 255))
                   : lv_color_mix(lv_color_hex(0xFF7F00), roze, (uint8_t) ((d - 0.55f) / 0.45f * 255));
}

// Een stukje van de lijn. Zelfde weg als schermrand(), in rechte stukken en bochten zodat de hoeken echt rond zijn.
struct Randstuk {
  float x1, y1, x2, y2, plek;  // plek: 0 tot 1 langs de rand
  int mx, my, hoek1, hoek2;    // bocht; hoek1 is -1 als het stuk recht is
};
/// inzet: afstand tot de schermrand; gat: halve opening onderaan, waar de paginastreepjes staan.
template<typename F> void langs_de_rand(F f, int inzet = 8, int straal = 18, int gat = 44) {
  struct Stuk { float lang; int x, y, dx, dy, hoek; };
  const int links = inzet + straal, rechts = (int) BREED - links, onder = (int) HOOG - links, midden = (int) BREED / 2;
  const float bocht = PI * straal / 2, half = midden - gat - links;
  const Stuk STUKKEN[] = {
      {half, midden - gat, (int) HOOG - inzet, -1, 0, -1}, {bocht, links, onder, 0, 0, 90},
      {(float) onder - links, inzet, onder, 0, -1, -1},    {bocht, links, links, 0, 0, 180},
      {(float) rechts - links, links, inzet, 1, 0, -1},    {bocht, rechts, links, 0, 0, 270},
      {(float) onder - links, (int) BREED - inzet, links, 0, 1, -1}, {bocht, rechts, onder, 0, 0, 0},
      {half, rechts, (int) HOOG - inzet, -1, 0, -1}};
  const float TOTAAL = half * 2 + (onder - links) * 2 + (rechts - links) + 4 * bocht;
  float begin = 0;
  for (const auto &s : STUKKEN) {
    const int n = (int) std::ceil(s.lang / 8);
    for (int i = 0; i < n; i++) {
      const float a = s.lang * i / n, b = s.lang * (i + 1) / n;
      auto plek = [&](float d) -> std::pair<float, float> {
        if (s.hoek < 0) return {s.x + s.dx * d, s.y + s.dy * d};
        const float h = s.hoek * PI / 180 + d / straal;
        return {s.x + straal * std::cos(h), s.y + straal * std::sin(h)};
      };
      const auto [x1, y1] = plek(a);
      const auto [x2, y2] = plek(b);
      f(Randstuk{x1, y1, x2, y2, (begin + (a + b) / 2) / TOTAAL, s.x, s.y,
                 s.hoek < 0 ? -1 : s.hoek + 90 * i / n, s.hoek < 0 ? -1 : s.hoek + 90 * (i + 1) / n});
    }
    begin += s.lang;
  }
}
inline const std::array<Punt, 121> &streepjes() {
  static const auto P = schermrand();
  return P;
}

constexpr int VERLOOP_INZET = 3, VERLOOP_STRAAL = 34;

inline void teken_rand(lv_event_t *e) {
  const Rand &r = rand_nu;
  if (r.soort == Rand::GEEN) return;
  lv_layer_t *laag = lv_event_get_layer(e);
  const lv_area_t &knip = laag->_clip_area;
  // Het scherm wordt in stroken getekend: sla over wat niet in deze strook valt.
  auto zichtbaar = [&](float x1, float y1, float x2, float y2) {
    return std::max(y1, y2) + 5 >= knip.y1 && std::min(y1, y2) - 5 <= knip.y2 &&
           std::max(x1, x2) + 5 >= knip.x1 && std::min(x1, x2) - 5 <= knip.x2;
  };
  auto lijn = [&](float x1, float y1, float x2, float y2, int breed, lv_color_t kleur, lv_opa_t dekking, bool rond) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.p1.x = std::lround(x1); d.p1.y = std::lround(y1);
    d.p2.x = std::lround(x2); d.p2.y = std::lround(y2);
    d.width = breed;
    d.round_start = d.round_end = rond;
    d.color = kleur;
    d.opa = dekking;
    lv_draw_line(laag, &d);
  };
  if (r.soort == Rand::STREEPJES) {
    for (int i = 0; i < 121; i++) {
      const Punt &p = streepjes()[i];
      const bool vol = r.vol(i / 120.0f);
      const float a = -3, b = (r.minuten ? i % 10 == 0 : vol) ? 9 : 4;
      if (!zichtbaar(p.x + p.nx * a, p.y + p.ny * a, p.x + p.nx * b, p.y + p.ny * b)) continue;
      lijn(p.x + p.nx * a, p.y + p.ny * a, p.x + p.nx * b, p.y + p.ny * b, vol ? 2 : 1, lv_color_hex(r.kleur),
           vol ? LV_OPA_COVER : LV_OPA_50, false);
    }
    return;
  }
  const bool verloop = r.soort == Rand::VERLOOP;
  const int straal = verloop ? VERLOOP_STRAAL : 18;
  auto stuk = [&](const Randstuk &s) {
    if (!zichtbaar(s.x1, s.y1, s.x2, s.y2)) return;
    const bool vol = verloop || s.plek <= r.tot;
    const int breed = verloop ? 4 : 6;
    const lv_color_t kleur = verloop ? portal_kleur(s.x1, s.y1) : vol ? lv_color_hex(r.kleur) : lv_color_white();
    const lv_opa_t dekking = vol ? LV_OPA_COVER : LV_OPA_30;
    if (s.hoek1 < 0) {
      lijn(s.x1, s.y1, s.x2, s.y2, breed, kleur, dekking, vol);
      return;
    }
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center.x = s.mx; d.center.y = s.my;
    d.radius = straal + breed / 2;  // LVGL meet tot de buitenkant
    d.width = breed;
    d.start_angle = s.hoek1;
    d.end_angle = s.hoek2 + (vol ? 1 : 0);
    d.color = kleur;
    d.opa = dekking;
    lv_draw_arc(laag, &d);
  };
  if (verloop) langs_de_rand(stuk, VERLOOP_INZET, straal, 0);  // sierlijn: helemaal rond en dicht op de rand
  else langs_de_rand(stuk);
}

/// Laat het Portal-verloop rond het scherm draaien. Vaak aanroepen; tien keer per seconde schuift het een stapje op.
/// Alleen vier smalle stroken en de hoeken worden getekend: een heel beeld per stapje is te veel voor dit scherm.
inline void draai_rand(lv_obj_t *lijn, uint32_t ms) {
  static constexpr uint32_t STAP = 100, SLAG = 12000;  // milliseconden
  static uint32_t vorige = 0;
  if (rand_nu.soort != Rand::VERLOOP || ms / STAP == vorige) return;
  vorige = ms / STAP;
  verloop_nu = Verloop((float) (ms % SLAG) / SLAG);
  auto ververs = [&](int x1, int y1, int x2, int y2) {
    const lv_area_t a{x1, y1, x2, y2};
    lv_obj_invalidate_area(lijn, &a);
  };
  constexpr int B = (int) BREED - 1, H = (int) HOOG - 1, DIK = 2 * VERLOOP_INZET + 1, HOEK = VERLOOP_INZET + VERLOOP_STRAAL;
  ververs(HOEK, 0, B - HOEK, DIK);
  ververs(HOEK, H - DIK, B - HOEK, H);
  ververs(0, HOEK, DIK, H - HOEK);
  ververs(B - DIK, HOEK, B, H - HOEK);
  // Elke hoek in twee helften, die elkaar iets overlappen.
  constexpr int LANG = HOEK, HALF = VERLOOP_INZET + (VERLOOP_STRAAL * 3 + 9) / 10 + 4;
  for (const bool rechts : {false, true})
    for (const bool onder : {false, true}) {
      auto spiegel = [&](int x1, int y1, int x2, int y2) {
        ververs(rechts ? B - x2 : x1, onder ? H - y2 : y1, rechts ? B - x1 : x2, onder ? H - y1 : y2);
      };
      spiegel(HALF - 8, 0, LANG, HALF);
      spiegel(0, HALF - 8, HALF, LANG);
    }
}

/// Verandert de rand. Tijdens het vegen wordt alleen het veranderde stuk opnieuw getekend, anders hapert het.
inline void zet_rand(lv_obj_t *lijn, const Rand &nieuw) {
  if (nieuw == rand_nu) return;
  const Rand oud = rand_nu;
  rand_nu = nieuw;
  if (oud.soort != nieuw.soort || oud.kleur != nieuw.kleur || oud.minuten != nieuw.minuten) {
    lv_obj_invalidate(lijn);
    return;
  }
  auto ververs = [&](float x1, float y1, float x2, float y2) {
    lv_area_t a{(int32_t) std::min(x1, x2) - 5, (int32_t) std::min(y1, y2) - 5, (int32_t) std::max(x1, x2) + 5, (int32_t) std::max(y1, y2) + 5};
    lv_obj_invalidate_area(lijn, &a);
  };
  if (nieuw.soort == Rand::STREEPJES) {
    for (int i = 0; i < 121; i++) {
      const Punt &p = streepjes()[i];
      if (oud.vol(i / 120.0f) != nieuw.vol(i / 120.0f)) ververs(p.x - p.nx * 3, p.y - p.ny * 3, p.x + p.nx * 9, p.y + p.ny * 9);
    }
  } else {
    langs_de_rand([&](const Randstuk &s) {
      if ((s.plek <= oud.tot) != (s.plek <= nieuw.tot)) ververs(s.x1, s.y1, s.x2, s.y2);
    });
  }
}

}  // namespace paneel
