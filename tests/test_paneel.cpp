#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include "../components/paneel/paneel.h"
using namespace paneel;

int main() {
  // Antwoorden van Homey: null, leeg of onzin is geen waarde
  assert(getal("17.3") == 17.3f); assert(getal("17") == 17.0f); assert(getal("-2.5") == -2.5f);
  assert(!getal("null")); assert(!getal("")); assert(!getal("abc")); assert(!getal("nan")); assert(!getal("12abc"));
  assert(janee("true") == true); assert(janee("false") == false); assert(!janee("null")); assert(!janee(""));
  // Vegen
  assert(doel(17, 0.1f) == 18.5f); assert(doel(24, 1) == 25); assert(doel(11, -1) == 10);
  assert(dim(60, 0.2f) == 86); assert(dim(5, -1) == 1); assert(dim(90, 1) == 100);
  // Portal-verloop dat langs de rand draait
  {
    auto deel = [](float x, float y, float draai) { return Verloop(draai).deel(x, y); };
    assert(std::fabs(deel(0, HOOG, 0)) < 0.001f && std::fabs(deel(BREED, 0, 0) - 1) < 0.001f);  // stand van de flashpagina
    for (float t = 0; t <= 1; t += 0.05f)
      for (float x : {0.0f, 100.0f, BREED})
        for (float y : {0.0f, 77.0f, HOOG}) {
          assert(deel(x, y, t) >= 0 && deel(x, y, t) <= 1);
          assert(std::fabs(deel(x, y, t) + deel(x, y, t + 0.5f) - 1) < 0.001f);  // halve slag: precies andersom
        }
    assert(std::fabs(deel(30, 40, 0) - deel(30, 40, 1)) < 0.001f);                // na een slag geen sprong
    assert(deel(BREED, HOOG / 2, 0.15f) > deel(BREED, HOOG / 2, 0));              // oranje gaat met de klok mee, van boven naar rechts
  }
  // Rand
  auto r = schermrand();
  for (auto &p : r) {
    assert(p.x >= 7.99f && p.x <= 232.01f && p.y >= 7.99f && p.y <= 312.01f);
    assert(std::fabs(std::hypot(p.nx, p.ny) - 1) < 0.01f);
    assert((120 - p.x) * p.nx + (160 - p.y) * p.ny > 0);  // wijst naar binnen
  }
  assert(std::fabs(r[0].y - 312) < 0.01f && r[0].x < 120 && r[120].x > 120);
  assert(r[30].x < 120);  // met de klok mee: eerst links omhoog
  for (int i = 1; i < 121; i++) assert(std::hypot(r[i].x - r[i-1].x, r[i].y - r[i-1].y) < 9);
  // Kleur en wit
  assert(kleur(120, 160).s < 0.02f); assert(kleur(120, 0).h < 0.01f && kleur(120, 0).s == 1);
  assert(std::fabs(kleur(240, 160).h - 0.25f) < 0.01f); assert(std::fabs(kleur(0, 160).h - 0.75f) < 0.01f);
  assert(wit(0) == 0 && wit(320) == 1 && wit(-5) == 0 && wit(400) == 1);
  // Achtergrondlicht, ook als de sensor omgekeerd werkt
  assert(licht(0, 0, 1) == 0.0f && licht(1, 0, 1) == 1.0f && licht(9, 0, 1) == 1.0f);
  assert(licht(2, 2, 0) == 0.0f && licht(0, 2, 0) == 1.0f); assert(licht(1, 1, 1) == 1.0f);
  // Rust: in het donker zachter, maar nooit minder dan 20% tenzij je Zacht kiest. Zonder meting gewoon helder.
  auto bijna = [](float a, float b) { return std::fabs(a - b) < 0.001f; };
  assert(bijna(schermlicht(Licht::AUTO, true, 0.38f), 0.2f) && bijna(schermlicht(Licht::AUTO, true, 3.0f), 0.2f) && bijna(schermlicht(Licht::AUTO, true, 0.14f), 0.5f));
  assert(bijna(schermlicht(Licht::AUTO, false, 0.38f), 0.6f) && bijna(schermlicht(Licht::AUTO, false, std::nullopt), 1) && bijna(schermlicht(Licht::AUTO, true, std::nullopt), 0.5f));
  assert(schermlicht(Licht::HELDER, true, 0.38f) == 0.5f && schermlicht(Licht::HELDER, false, 0.38f) == 1.0f && schermlicht(Licht::ZACHT, true, 0.14f) < 0.2f);
  assert(doel(20, 0.2f, {4, 35, 0.5f}) == 23.0f && doel(20, 5, {4, 35, 0.5f}) == 35.0f && doel(20, 0.1f, {16, 30, 1}) == 22.0f && doel(20, 5) == 25.0f);
  assert(stand(0, 0.5f) == 65 && stand(50, -1) == 0 && stand(98, 1) == 100 && stand(33, 0) == 35);
  // Een antwoord tijdens of vlak na het vegen verandert niets onder je vinger
  Waarde w; w.uit_homey(60, 0); assert(w.v == 60);
  w.pak(); w.uit_homey(20, 100); assert(w.v == 60);
  w.laat(80, 200); w.uit_homey(60, 1000); assert(w.v == 80);
  w.uit_homey(75, 3300); assert(w.v == 75);
  w.uit_homey(std::nullopt, 9000); assert(!w.v);
  Waarde o; o.laat(10, 0xFFFFFF00u); o.uit_homey(5, 100); assert(o.v == 10); o.uit_homey(5, 4000); assert(o.v == 5);  // teller loopt over
  // ijking van het drukgevoelige scherm: vier hoekvlakken, volgorde linksboven, rechtsboven, linksonder, rechtsonder
  auto druk = [](bool wissel, bool sx, bool sy) {
    std::array<Ruw, 4> r{};
    for (int i = 0; i < 4; i++) {
      float x = IJKPUNTEN[i].x / BREED, y = IJKPUNTEN[i].y / HOOG;
      if (sx) x = 1 - x;
      if (sy) y = 1 - y;
      int a = 300 + std::lround(x * 3400), b = 200 + std::lround(y * 3600);
      r[i] = wissel ? Ruw{b, a} : Ruw{a, b};
    }
    return r;
  };
  for (int k = 0; k < 8; k++) {
    auto u = ijk(druk(k & 1, k & 2, k & 4));
    assert(u && u->wissel == bool(k & 1));
    assert(std::abs(u->x0 - (k & 2 ? 3700 : 300)) <= 3 && std::abs(u->x1 - (k & 2 ? 300 : 3700)) <= 3);
    assert(std::abs(u->y0 - (k & 4 ? 3800 : 200)) <= 3 && std::abs(u->y1 - (k & 4 ? 200 : 3800)) <= 3);
  }
  auto scheef = druk(false, false, false);
  scheef[2] = scheef[0];  // twee keer dezelfde hoek getikt
  assert(!ijk(scheef));
  scheef = druk(false, false, false);
  std::swap(scheef[2], scheef[3]);  // verkeerde volgorde
  assert(!ijk(scheef));
  assert(!ijk({}));
  // Teksten op het startscherm
  assert(datum(4, 24, 12) == "donderdag 24 december" && datum(0, 1, 3) == "zondag 1 maart");
  assert(graden(17.3f) == "17,3°" && graden(20) == "20,0°" && graden(-0.5f) == "-0,5°");
  auto balk = [](std::vector<Contact> c, std::optional<float> t = 17.3f) { return statusregel(c, t, "Kamer"); };
  const std::optional<bool> weet_niet;
  assert(balk({{"Voordeur", false}, {"Raam", false}}).tekst == "Alles dicht · 17,3° binnen" && !balk({{"Voordeur", false}}).let_op);
  assert(balk({{"Voordeur", false}}, std::nullopt).tekst == "Alles dicht");
  assert(statusregel({{"A", false}, {"B", false}}, 17.3f, "K", 3).tekst == "2 deuren dicht · 17,3°");  // niet beweren wat we niet weten
  assert(balk({{"Voordeur", true}, {"Raam", false}}).tekst == "Voordeur open · 17,3°" && balk({{"Voordeur", true}}).let_op);  // temperatuur blijft erbij
  assert(balk({{"Voordeur", true}, {"Raam", true}, {"Luik", true}}).tekst == "Voordeur +2 open · 17,3°");
  assert(balk({{"Voordeur", true}, {"Raam", weet_niet}}).tekst == "Voordeur open · 17,3°");
  assert(balk({{"Voordeur", false}, {"Raam", weet_niet}}).tekst == "Deuren onbekend · 17,3°");  // nooit "Alles dicht" als dat niet zeker is
  assert(balk({{"Voordeur", true, false}}).tekst == "Binnen 17,3°" && balk({}, std::nullopt).tekst == "Kamer");
  assert(knip("Kelderdeur naar buiten", 15) == "Kelderdeur naa…" && knip("Tür", 3) == "Tür" && knip("Türen", 3) == "Tü…" && knip("Deur links", 6) == "Deur…");
  // De hele weg van een vinger, zoals ESPHome hem aflegt: meting, omrekenen (liggend, 320x240), en dan draait LVGL 270 graden.
  // Voor elke manier waarop het aanraakvlak gemonteerd kan zijn, moet hetzelfde punt eruit komen.
  for (int m = 0; m < 8; m++) {
    auto meting = [&](int x, int y) {
      int rx = 300 + x * 14, ry = 250 + y * 11;
      if (m & 1) rx = 4095 - rx;
      if (m & 2) ry = 4095 - ry;
      return m & 4 ? Ruw{ry, rx} : Ruw{rx, ry};
    };
    std::array<Ruw, 4> tik;
    for (int i = 0; i < 4; i++) tik[i] = meting(IJKPUNTEN[i].x, IJKPUNTEN[i].y);
    const Aanraakstand a = aanraakstand(*ijk(tik));
    for (auto [x, y] : {std::pair{120, 40}, {30, 30}, {220, 300}, {60, 200}}) {
      Ruw r = meting(x, y);
      if (a.wissel) std::swap(r.x, r.y);
      auto deel = [](int v, int min, int max, bool om) { const float d = (float) (v - min) / (max - min); return om ? 1 - d : d; };
      const int lx = deel(r.x, a.x_min, a.x_max, a.spiegel_x) * 320, ly = deel(r.y, a.y_min, a.y_max, a.spiegel_y) * 240;
      assert(std::abs(240 - ly - 1 - x) <= 2 && std::abs(lx - y) <= 2);  // LvglComponent::rotate_coordinates
    }
  }
  puts("alle tests geslaagd");
}
