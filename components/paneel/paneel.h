#pragma once
// Rekenregels van het huispaneel. Zonder ESPHome, zodat tests/run.sh ze op de server kan testen.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace paneel {

constexpr float PI = 3.14159265f;
constexpr float BREED = 240, HOOG = 320;

inline std::optional<float> getal(std::string_view body) {
  std::string s(body);
  if (s.empty() || !((s[0] >= '0' && s[0] <= '9') || s[0] == '-')) return std::nullopt;
  char *eind;
  float v = std::strtof(s.c_str(), &eind);
  if (*eind != '\0' || !std::isfinite(v)) return std::nullopt;
  return v;
}

inline std::optional<bool> janee(std::string_view body) {
  if (body == "true") return true;
  if (body == "false") return false;
  return std::nullopt;
}

// dy: deel van de schermhoogte, omhoog is positief
/// Wat een thermostaat aankan. Meldt Homey niets, dan een veilig gewoon bereik.
struct Bereik {
  float min = 10, max = 25, stap = 0.5f;
  bool klopt() const { return min < max && min >= -50 && max <= 100; }
  float deel(float v) const { return std::clamp((v - min) / (max - min), 0.0f, 1.0f); }  // plaats langs de schermrand
};
inline float doel(float begin, float dy, const Bereik &b = {}) {
  return std::clamp(std::round((begin + dy * 15) / b.stap) * b.stap, b.min, b.max);
}
/// Zonwering in stappen van vijf procent; 0 is dicht.
inline int stand(int begin, float dy) { return std::clamp((int) std::lround((begin + dy * 130) / 5) * 5, 0, 100); }
inline int dim(int begin, float dy) { return std::clamp((int) std::lround(begin + dy * 130), 1, 100); }

struct Punt { float x, y, nx, ny; };

/// Het Portal-verloop over het scherm, van paars (0) naar oranje (1). draai: 0 tot 1 is een hele slag met de klok mee.
struct Verloop {
  float c, s;
  explicit Verloop(float draai = 0) : c(std::cos(PI / 3 - draai * 2 * PI)), s(std::sin(PI / 3 - draai * 2 * PI)) {}
  float deel(float x, float y) const {
    return std::clamp(((x / BREED - 0.5f) * c + (0.5f - y / HOOG) * s) / (std::fabs(c) + std::fabs(s)) + 0.5f, 0.0f, 1.0f);
  }
};

// 121 punten langs de schermrand, met een opening middenonder voor de paginastreepjes.
inline std::array<Punt, 121> schermrand() {
  constexpr float M = 8, R = 18, L = M, T = M, RE = BREED - M, O = HOOG - M, A = 76, B = 164, Q = PI * R / 2;
  const float stuk[] = {A - L - R, Q, O - T - 2 * R, Q, RE - L - 2 * R, Q, O - T - 2 * R, Q, RE - R - B};
  float totaal = 0;
  for (float s : stuk) totaal += s;
  auto bocht = [&](float cx, float cy, float van, float d) {
    float h = van + d / R;
    return Punt{cx + R * std::cos(h), cy + R * std::sin(h), -std::cos(h), -std::sin(h)};
  };
  std::array<Punt, 121> uit{};
  for (int i = 0; i < 121; i++) {
    float d = totaal * i / 120;
    int k = 0;
    while (k < 8 && d > stuk[k]) d -= stuk[k++];
    switch (k) {
      case 0: uit[i] = {A - d, O, 0, -1}; break;
      case 1: uit[i] = bocht(L + R, O - R, PI / 2, d); break;
      case 2: uit[i] = {L, O - R - d, 1, 0}; break;
      case 3: uit[i] = bocht(L + R, T + R, PI, d); break;
      case 4: uit[i] = {L + R + d, T, 0, 1}; break;
      case 5: uit[i] = bocht(RE - R, T + R, PI * 1.5f, d); break;
      case 6: uit[i] = {RE, T + R + d, -1, 0}; break;
      case 7: uit[i] = bocht(RE - R, O - R, 0, d); break;
      default: uit[i] = {RE - R - d, O, 0, -1}; break;
    }
  }
  return uit;
}

struct HS { float h, s; };
// Kleurveld: wit in het midden, rood boven, met de klok mee. Zelfde veld als in voorbeeld/index.html.
inline HS kleur(float x, float y) {
  float dx = x - BREED / 2, dy = y - HOOG / 2, h = std::atan2(dx, -dy) / (2 * PI);
  return {h < 0 ? h + 1 : h, std::min(1.0f, std::hypot(dx, dy) / 124)};
}
inline float wit(float y) { return std::clamp(y / HOOG, 0.0f, 1.0f); }

/// Hoe licht het in de kamer is, van 0 tot 1. donker en helder zijn sensorwaarden in volt; donker mag hoger zijn.
inline float licht(float sensor, float donker, float helder) {
  if (donker == helder) return 1.0f;
  return std::clamp((sensor - donker) / (helder - donker), 0.0f, 1.0f);
}
enum class Licht : uint8_t { AUTO, HELDER, ZACHT };
/// Hoe fel het scherm brandt. In rust nooit onder 20%, behalve als je zelf Zacht kiest: donkerder was niet te lezen.
inline float schermlicht(Licht keuze, bool rust, std::optional<float> volt) {
  // 0,38 V is gemeten in een donkere kamer. De lichte kant is een schatting: het scherm Helderheid toont de gemeten waarde.
  constexpr float DONKER = 0.38f, LICHT = 0.15f;
  if (keuze == Licht::HELDER) return rust ? 0.5f : 1.0f;
  if (keuze == Licht::ZACHT) return rust ? 0.12f : 0.5f;
  const float l = volt ? licht(*volt, DONKER, LICHT) : 1.0f;
  return rust ? 0.2f + 0.3f * l : 0.6f + 0.4f * l;
}

// Een waarde die zowel jij (vegen) als Homey kan veranderen.
struct Waarde {
  static constexpr uint32_t RUST_MS = 3000;  // Homey heeft even nodig om de nieuwe stand te melden
  std::optional<float> v;
  bool vast = false, net_los = false;
  uint32_t los_ms = 0;
  void pak() { vast = true; }
  void laat(float nieuw, uint32_t nu) { v = nieuw; vast = false; net_los = true; los_ms = nu; }
  void uit_homey(std::optional<float> n, uint32_t nu) {
    if (vast || (net_los && nu - los_ms < RUST_MS)) return;
    net_los = false;
    v = n;
  }
};

// IJking van het drukgevoelige scherm. Je tikt op vier punten; daaruit volgen draaiing, spiegeling en bereik.
struct Ruw { int x, y; };
constexpr std::array<Punt, 4> IJKPUNTEN{{{30, 30, 0, 0}, {210, 30, 0, 0}, {30, 290, 0, 0}, {210, 290, 0, 0}}};
struct IJking {
  bool wissel;
  int16_t x0, x1, y0, y1;  // gemeten waarde aan de linker-, rechter-, boven- en onderrand
};
// Volgorde: linksboven, rechtsboven, linksonder, rechtsonder. Geen uitkomst als de tikken niet kloppen.
inline std::optional<IJking> ijk(std::array<Ruw, 4> r) {
  const bool wissel = std::abs(r[1].x - r[0].x) < std::abs(r[1].y - r[0].y);
  if (wissel) for (auto &p : r) std::swap(p.x, p.y);
  const float links = (r[0].x + r[2].x) / 2.0f, rechts = (r[1].x + r[3].x) / 2.0f;
  const float boven = (r[0].y + r[1].y) / 2.0f, onder = (r[2].y + r[3].y) / 2.0f;
  const float dx = rechts - links, dy = onder - boven;
  if (std::abs(dx) < 800 || std::abs(dy) < 800) return std::nullopt;
  // Overliggende tikken moeten ongeveer op een lijn liggen.
  if (std::abs(r[0].x - r[2].x) > std::abs(dx) / 4 || std::abs(r[1].x - r[3].x) > std::abs(dx) / 4 ||
      std::abs(r[0].y - r[1].y) > std::abs(dy) / 4 || std::abs(r[2].y - r[3].y) > std::abs(dy) / 4)
    return std::nullopt;
  const float px = dx / (IJKPUNTEN[1].x - IJKPUNTEN[0].x), py = dy / (IJKPUNTEN[2].y - IJKPUNTEN[0].y);
  const float x0 = links - px * IJKPUNTEN[0].x, y0 = boven - py * IJKPUNTEN[0].y;
  auto g = [](float v) { return (int16_t) std::lround(v); };
  return IJking{wissel, g(x0), g(x0 + px * BREED), g(y0), g(y0 + py * HOOG)};
}

// Instelling voor ESPHome. LVGL draait elke aanraking zelf nog 270 graden (hoort bij lvgl: rotation: 270),
// dus hier komt het punt liggend uit: x is de hoogte op het scherm, y loopt van rechts naar links.
struct Aanraakstand { bool wissel, spiegel_x, spiegel_y; int16_t x_min, x_max, y_min, y_max; };
inline Aanraakstand aanraakstand(const IJking &u) {
  return {!u.wissel, u.y0 > u.y1, u.x0 < u.x1, std::min(u.y0, u.y1), std::max(u.y0, u.y1), std::min(u.x0, u.x1), std::max(u.x0, u.x1)};
}

// weekdag: 0 is zondag, maand: 1 tot 12
inline std::string datum(int weekdag, int dag, int maand) {
  static const char *const D[] = {"zondag", "maandag", "dinsdag", "woensdag", "donderdag", "vrijdag", "zaterdag"};
  static const char *const M[] = {"januari", "februari", "maart", "april", "mei", "juni", "juli",
                                  "augustus", "september", "oktober", "november", "december"};
  if (weekdag < 0 || weekdag > 6 || maand < 1 || maand > 12) return "";
  return std::string(D[weekdag]) + " " + std::to_string(dag) + " " + M[maand - 1];
}

inline std::string graden(float v) {
  const int t = (int) std::lround(v * 10);
  return std::string(t < 0 ? "-" : "") + std::to_string(std::abs(t) / 10) + "," + std::to_string(std::abs(t) % 10) + "°";
}

/// Kort een naam in tot n letters. Letters met een accent zijn meer dan een byte, die blijven heel.
inline std::string knip(const std::string &s, int n) {
  int k = 0;
  size_t vorige = 0;
  for (size_t i = 0; i < s.size(); i++) {
    if (((unsigned char) s[i] & 0xC0) == 0x80) continue;
    if (k == n - 1) vorige = i;
    if (++k > n) {
      while (vorige && s[vorige - 1] == ' ') vorige--;
      return s.substr(0, vorige) + "…";
    }
  }
  return s;
}

struct Contact {  // een deur of raam
  std::string naam;
  std::optional<bool> open{};
  bool zichtbaar = true;
};
struct Regel {
  std::string tekst;
  bool let_op = false;  // oranje, met een lichtlijn langs de schermrand
};
/// De balk onderaan het startscherm: wat er open staat, met altijd de temperatuur erbij als die er is.
inline Regel statusregel(const std::vector<Contact> &contacten, std::optional<float> binnen, const std::string &ruimte,
                          int meer = 0) {  // meer: deuren die niet in de lijst passen
  const std::string warm = binnen ? " · " + graden(*binnen) : "";
  const Contact *eerste = nullptr;
  int open = 0, bekend = 0, telt = 0;
  for (auto &c : contacten) {
    if (!c.zichtbaar) continue;
    telt++;
    bekend += c.open.has_value();
    if (!c.open.value_or(false)) continue;
    if (!open++) eerste = &c;
  }
  if (open == 1) return {knip(eerste->naam, 15) + " open" + warm, true};
  if (open) return {knip(eerste->naam, 11) + " +" + std::to_string(open - 1) + " open" + warm, true};
  if (!telt) return {binnen ? "Binnen " + graden(*binnen) : ruimte};
  if (bekend < telt) return {"Deuren onbekend" + warm};
  if (meer) return {std::to_string(telt) + " deuren dicht" + warm};  // over de rest weten we niets
  return {"Alles dicht" + warm + (binnen ? " binnen" : "")};
}

}  // namespace paneel
