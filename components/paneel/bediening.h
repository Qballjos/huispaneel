#pragma once
// Wat het paneel doet als je veegt of tikt. Zonder ESPHome en LVGL, zodat tests/run.sh het kan testen.
// Schermmaten staan hier en in schermen.h; verander ze samen.
#include <cctype>
#include <cstdio>
#include <memory>
#include <vector>
#include "paneel.h"
#if __has_include("esphome/components/homey/ruimte.h")
#include "esphome/components/homey/ruimte.h"
#elif __has_include("ruimte.h")
#include "ruimte.h"  // in de simulatie
#else
#include "../homey/ruimte.h"  // in de tests
#endif

namespace paneel {

namespace dev = esphome::homey::dev;
using esphome::homey::Ding;
using esphome::homey::Inhoud;

enum class Scherm : uint8_t { START, LAMPEN, KLIMAAT, MOODS, SLAAP, MUZIEK, WEER, TIMER, UPDATE, FLOWS, PANEEL, RUIMTE, KEUZE, OPNIEUW, ZONWERING, MELDERS, LICHT };
/// Het menu Paneel, van boven naar beneden.
constexpr Scherm PANEEL_RIJEN[] = {Scherm::RUIMTE, Scherm::KEUZE, Scherm::LICHT, Scherm::MELDERS, Scherm::UPDATE, Scherm::OPNIEUW};
enum class Blad : uint8_t { KNOP, KLEUR, WIT, LIJST };  // de pagina's van Lampen
enum class Weerbeeld : uint8_t { ZON, MAAN, HALF, WOLK, REGEN, SNEEUW };
enum class Stand : uint8_t { ONBEKEND, VERWARMEN, KOELEN, AUTO, AAN, ECO, UIT };  // AAN: een stand die wij niet kennen

struct Opdracht {
  enum Soort : uint8_t { ZET, MOOD, FLOW, UPDATE, RUIMTE, VINK, OPNIEUW, ZOEK, LICHT } soort;
  int nr;                 // plaats van het apparaat, de mood of de flow; zie dev in ruimte.h
  std::string cap, json;  // bij RUIMTE en VINK is cap het ID
};

struct Lamp {
  std::string naam, kort;
  uint8_t kan = 0;  // zie Ding
  bool zichtbaar = true, bereikbaar = false;
  Waarde aan{}, dim{}, tint{}, verz{}, warmte{};
  bool bruikbaar() const { return zichtbaar && bereikbaar && aan.v.has_value(); }
  bool brandt() const { return bruikbaar() && *aan.v > 0.5f; }
};

struct Zon {  // rolgordijn, gordijn, screen of zonnescherm
  std::string naam;
  uint8_t kan = 0;  // zie Ding
  bool zichtbaar = true, bereikbaar = false;
  Waarde open{};    // in procenten, 0 is dicht
  bool bruikbaar() const { return zichtbaar && bereikbaar; }
};
struct Melder {
  bool rook = false, weg = false, zwak = false;  // zwak: Homey zelf meldt een bijna lege batterij
  std::optional<float> batterij{};
  bool leeg() const { return zwak || (batterij && *batterij <= 20); }
};

struct Bol { int lamp, x, y; };
struct Plek { int x, y; };

/// Ronde knoppen van 58 met een woord eronder, hooguit drie naast elkaar. x en y zijn linksboven.
inline Plek knop_plek(int i, int n) {
  const int boven = n <= 3 ? n : (n + 1) / 2, rij = i >= boven, in_rij = rij ? n - boven : boven, k = i - rij * boven;
  static constexpr int X[4][3] = {{}, {91}, {46, 136}, {24, 91, 158}};
  return {X[std::clamp(in_rij, 1, 3)][k], n <= 3 ? 128 : rij ? 194 : 100};
}
/// Welke van n knoppen op dit punt ligt, of -1.
inline int knop_op(int x, int y, int n) {
  for (int i = 0; i < n; i++) {
    const Plek p = knop_plek(i, n);
    if (std::abs(x - p.x - 29) <= 36 && y >= p.y - 10 && y < p.y + (n <= 3 ? 97 : 84)) return i;
  }
  return -1;
}
/// Het midden van een rondje om Lampen heen op het startscherm, met de klok mee vanaf boven.
/// Zes rondjes, of zeven als de ruimte zonwering heeft.
inline Plek app_plek(int i, int n) {
  static constexpr Plek ZES[] = {{120, 50}, {193, 94}, {193, 182}, {120, 226}, {47, 182}, {47, 94}};
  if (n == 6) return ZES[i % 6];
  const float h = 2 * PI * i / n;
  return {(int) std::lround(120 + 78 * std::sin(h)), (int) std::lround(138 - 90 * std::cos(h))};
}

/// Homey noemt het weer bijvoorbeeld "clouds_heavy_day". Onbekend wordt een wolk.
inline Weerbeeld weerbeeld(const std::string &s) {
  auto heeft = [&](const char *w) { return s.find(w) != std::string::npos; };
  if (heeft("snow") || heeft("hail")) return Weerbeeld::SNEEUW;
  if (heeft("rain") || heeft("thunder") || heeft("drizzle")) return Weerbeeld::REGEN;
  if (heeft("clear") || heeft("sun")) return heeft("night") ? Weerbeeld::MAAN : Weerbeeld::ZON;
  if (heeft("light") || heeft("partly")) return Weerbeeld::HALF;
  return Weerbeeld::WOLK;
}
struct Weer {
  struct Uur { uint32_t tijd = 0; std::optional<float> temp{}; Weerbeeld beeld = Weerbeeld::WOLK; };
  std::optional<float> temp{};
  std::string tekst;
  Weerbeeld beeld = Weerbeeld::WOLK;
  bool nacht = false;
  struct Dag { uint32_t tijd = 0; std::optional<float> min{}, max{}; Weerbeeld beeld = Weerbeeld::WOLK; };
  std::array<Uur, 5> uren{};  // meer geeft Homey niet
  std::array<Dag, 6> dagen{};
};

class Bediening {
 public:
  static constexpr int LAMP_Y = 46, LAMP_H = 43, LAMP_N = 6;  // lijst met lampen
  static constexpr int RIJ_Y = 58, RIJ_H = 47, RIJ_N = 5;     // alle andere lijsten
  static constexpr int MOOD_X = 12, MOOD_Y = 50, MOOD_B = 72, MOOD_H = 88, MOOD_N = 6;

  std::vector<Lamp> lampen;
  std::vector<Zon> zonwering;
  std::vector<Contact> contacten;
  std::vector<Melder> melders;  // rookmelders, in de volgorde van inhoud().rook
  std::optional<float> binnen, vocht;
  bool verwarmt = false, koelt = false;
  Licht licht_keuze = Licht::AUTO;
  std::optional<float> volt;  // van de lichtsensor
  Weer weer;
  std::string nummer, artiest;
  std::string update_versie;  // leeg: niets nieuws
  int voortgang = -1;         // bijwerken bezig, in procenten

  // Wat er in de ruimte is. Komt van Homey; vinkjes zijn de kenmerken waar de gebruiker van de standaard afwijkt.
  void zet_inhoud(std::shared_ptr<const Inhoud> nieuw, std::vector<uint32_t> vinkjes) {
    if (!nieuw) return;
    const auto oud = this->inhoud_;
    this->inhoud_ = std::move(nieuw);
    this->vinkjes_ = std::move(vinkjes);
    const Inhoud &i = *this->inhoud_;
    this->gebaar_ = Gebaar::GEEN;
    this->lampen.clear();
    for (auto &l : i.lampen) this->lampen.push_back({l.naam, this->letters_(l.naam), l.kan, this->aangevinkt(l)});
    this->contacten.clear();
    for (auto &c : i.contacten) this->contacten.push_back({c.naam, {}, this->aangevinkt(c)});
    this->zonwering.clear();
    for (auto &z : i.zonwering) this->zonwering.push_back({z.naam, z.kan, this->aangevinkt(z)});
    // Een alarm blijft staan zolang die melder er nog is.
    std::vector<Melder> melders(i.rook.size());
    for (size_t n = 0; n < i.rook.size(); n++)
      for (size_t k = 0; oud && k < oud->rook.size() && k < this->melders.size(); k++)
        if (oud->rook[k].id == i.rook[n].id) melders[n] = this->melders[k];
    this->melders = std::move(melders);
    if (!oud || oud->thermostaat.id != i.thermostaat.id || oud->thermometer.id != i.thermometer.id) {
      this->binnen.reset();
      this->vocht.reset();
      this->verwarmt = this->koelt = this->thermostaat_ = this->doel_wacht_ = this->standen_bekend_ = false;
      this->doel_ = this->eco_ = this->modus_nr_ = {};
      this->modusnaam_ = {};
      this->bereik_ = {};
    }
    if (!oud || oud->speaker.id != i.speaker.id) {
      this->speaker_ = false;
      this->nummer = this->artiest = "";
      this->duur_ = 0;
      this->pos_bericht_ = -1;
      this->speelt_ = this->volume_ = {};
    }
    this->mood_ = this->flow_ = -1;
    this->pagina_ = std::min(this->pagina_, this->paginas() - 1);
    if (this->wacht_op_ && !i.id.empty() && i.id == this->gekozen_) {
      this->wacht_op_ = false;
      this->open(Scherm::KEUZE);  // meteen laten zien wat er gevonden is
    } else if (i.id.empty() && !i.ruimtes.empty() && !this->gevraagd_ && this->scherm_ == Scherm::START) {
      this->gevraagd_ = true;
      this->open(Scherm::RUIMTE);
    }
  }
  const Inhoud &inhoud() const {
    static const Inhoud LEEG;
    return this->inhoud_ ? *this->inhoud_ : LEEG;
  }
  bool heeft_inhoud() const { return this->inhoud_ != nullptr; }
  const std::string &ruimte() const { return this->inhoud().naam; }
  bool aangevinkt(const Ding &d) const {
    const uint32_t k = esphome::homey::kenmerk(d.id);
    return d.standaard != (std::find(this->vinkjes_.begin(), this->vinkjes_.end(), k) != this->vinkjes_.end());
  }
  /// Of een app op het startscherm hier iets te doen heeft. Zonder lijst van Homey weten we dat nog niet.
  bool heeft(Scherm s) const {
    if (!this->inhoud_) return true;
    const Inhoud &i = *this->inhoud_;
    switch (s) {
      case Scherm::LAMPEN: return !this->zicht_lampen().empty();
      case Scherm::ZONWERING: return !this->zicht_zon().empty();
      case Scherm::KLIMAAT: return (bool) i.thermostaat;
      case Scherm::MOODS: return !i.moods.empty() || i.slaap;
      case Scherm::MUZIEK: return (bool) i.speaker;
      case Scherm::FLOWS: return !this->zicht_flows().empty();
      default: return true;
    }
  }
  std::vector<int> zicht_lampen() const {
    std::vector<int> uit;
    for (size_t i = 0; i < this->lampen.size(); i++) if (this->lampen[i].zichtbaar) uit.push_back((int) i);
    return uit;
  }
  std::vector<int> zicht_zon() const {
    std::vector<int> uit;
    for (size_t i = 0; i < this->zonwering.size(); i++) if (this->zonwering[i].zichtbaar) uit.push_back((int) i);
    return uit;
  }
  std::vector<int> zicht_flows() const {
    std::vector<int> uit;
    const auto &f = this->inhoud().flows;
    for (size_t i = 0; i < f.size(); i++) if (this->aangevinkt(f[i])) uit.push_back((int) i);
    return uit;
  }
  /// Welk deel van een lijst op deze pagina staat.
  template<typename T> std::vector<T> op_pagina(const std::vector<T> &alles, int per, int pagina) const {
    const size_t a = std::min(alles.size(), (size_t) std::max(0, pagina) * per), b = std::min(alles.size(), a + per);
    return {alles.begin() + a, alles.begin() + b};
  }
  /// Lampen: welke pagina dit is. Kleur en wit zijn er alleen als een lamp dat kan.
  Blad blad() const {
    const auto b = this->bladen_();
    return b[std::min<size_t>(this->pagina_, b.size() - 1)];
  }
  int lijst_pagina() const {
    const auto b = this->bladen_();
    return this->pagina_ - (int) (std::find(b.begin(), b.end(), Blad::LIJST) - b.begin());
  }
  /// Het scherm met vinkjes: elke soort begint op een eigen pagina.
  struct Vinkpagina {
    const char *kop = nullptr;
    std::vector<const Ding *> rijen;
  };
  Vinkpagina vinkpagina() const {
    int p = this->pagina_;
    for (auto &[kop, lijst] : this->vinklijsten_()) {
      const int n = blz_(lijst->size(), RIJ_N);
      if (p >= n) { p -= n; continue; }
      Vinkpagina v{kop, {}};
      for (size_t i = p * RIJ_N; i < lijst->size() && i < (size_t) (p + 1) * RIJ_N; i++) v.rijen.push_back(&(*lijst)[i]);
      return v;
    }
    return {};
  }
  /// De naam van de ruimte die gekozen is en waar het paneel nu in zoekt, of leeg.
  std::string zoekt() const {
    if (this->wacht_op_)
      for (auto &r : this->inhoud().ruimtes) if (r.id == this->gekozen_) return r.naam;
    return "";
  }
  Regel status() const { return statusregel(this->contacten, this->binnen, this->ruimte(), this->inhoud().meer_contacten); }
  /// Wat er om en om in de balk op het startscherm staat. De eerste is altijd de status.
  std::vector<Regel> regels() const {
    std::vector<Regel> uit{this->status()};
    int weg = 0, leeg = 0;
    for (auto &m : this->melders) m.weg ? weg++ : leeg += m.leeg();
    auto meld = [&](int n, const char *wat, bool let_op) {
      if (n) uit.push_back({(n == 1 ? std::string("Rookmelder") : std::to_string(n) + " rookmelders") + wat, let_op});
    };
    meld(weg, " onbereikbaar", true);
    meld(leeg, " bijna leeg", false);
    meld(this->inhoud().meer_rook, " niet gevolgd", false);
    return uit;
  }
  /// Hoe fel het scherm nu hoort te branden. Een alarm is altijd op volle sterkte.
  float licht_nu(bool rust) const { return this->rook() || this->timer_klaar_ ? 1.0f : schermlicht(this->licht_keuze, rust, this->volt); }

  Scherm scherm() const { return this->scherm_; }
  int pagina() const { return this->pagina_; }
  int paginas() const {
    switch (this->scherm_) {
      case Scherm::LAMPEN: return (int) this->bladen_().size();
      case Scherm::WEER: return 3;  // nu, per uur, per dag
      case Scherm::ZONWERING: {     // alles samen, en bij meer dan een ook elk apart
        const size_t n = this->zicht_zon().size();
        return n > 1 ? 1 + blz_(n, LAMP_N) : 1;
      }
      case Scherm::PANEEL: return blz_(std::size(PANEEL_RIJEN), RIJ_N);
      case Scherm::MELDERS: return std::max(1, blz_(this->melders.size(), RIJ_N));
      case Scherm::KLIMAAT: return this->inhoud().thermostaat.kan & (Ding::NEST | Ding::STAND) ? 2 : 1;
      case Scherm::MUZIEK: return 2;
      case Scherm::MOODS: return std::max(1, blz_(this->inhoud().moods.size(), MOOD_N));
      case Scherm::FLOWS: return std::max(1, blz_(this->zicht_flows().size(), RIJ_N));
      case Scherm::RUIMTE: return this->wacht_op_ ? 1 : std::max(1, blz_(this->inhoud().ruimtes.size(), RIJ_N));
      case Scherm::KEUZE: {
        int n = 0;
        for (auto &v : this->vinklijsten_()) n += blz_(v.second->size(), RIJ_N);
        return std::max(1, n);
      }
      default: return 1;
    }
  }
  /// Bij deze schermen gaat het paneel niet vanzelf naar de klok.
  bool blijft_aan() const {
    return this->scherm_ == Scherm::TIMER || this->scherm_ == Scherm::MUZIEK || (this->scherm_ == Scherm::RUIMTE && this->wacht_op_);
  }
  int mood() const { return this->mood_; }
  /// Welke flow net is aangetikt, of -1.
  int flow_gestart() const { return this->flow_; }
  /// Er wordt nu op- of neergeveegd om iets in te stellen.
  bool sleept() const { return this->gebaar_ == Gebaar::REGEL; }
  int bol_vast() const { return this->gebaar_ == Gebaar::BOL ? this->bol_.lamp : -1; }
  bool rook() const { return this->rook_aan_() && (int32_t) (this->nu_ - this->rook_weg_tot_) >= 0; }
  std::string rook_naam() const {
    for (size_t i = 0; i < this->melders.size(); i++)
      if (this->melders[i].rook && i < this->inhoud().rook.size()) return this->inhoud().rook[i].naam;
    return "";
  }
  std::string melding() const { return (int32_t) (this->nu_ - this->melding_tot_) < 0 ? "Niet gelukt" : ""; }

  void open(Scherm s) {
    // De lijsten kunnen in Homey veranderd zijn sinds de vorige keer.
    if ((s == Scherm::RUIMTE || s == Scherm::KEUZE || s == Scherm::FLOWS) && !this->wacht_op_) this->uit_rij_.push_back({Opdracht::ZOEK, 0, "", ""});
    if (s != Scherm::RUIMTE) this->wacht_op_ = false;
    this->scherm_ = s;
    this->pagina_ = 0;
    this->gebaar_ = Gebaar::GEEN;
  }

  bool iets_aan() const {
    return std::any_of(lampen.begin(), lampen.end(), [](const Lamp &l) { return l.brandt(); });
  }
  bool lampen_bekend() const {
    return std::any_of(lampen.begin(), lampen.end(), [](const Lamp &l) { return l.bruikbaar(); });
  }
  int groep_dim() const {
    if (this->sleept() && this->scherm_ == Scherm::LAMPEN) return (int) this->sleep_nu_;
    float som = 0;
    int n = 0;
    for (auto &l : lampen)
      if (l.brandt() && l.dim.v) { som += *l.dim.v; n++; }
    return n ? std::max(1, (int) std::lround(som / n)) : 0;
  }
  /// Hoe ver alle zonwering samen openstaat, in procenten. Leeg als dat nergens bekend is.
  std::optional<int> zon_stand() const {
    if (this->sleept() && this->scherm_ == Scherm::ZONWERING) return (int) this->sleep_nu_;
    float som = 0;
    int n = 0;
    for (auto &z : this->zonwering) if (z.bruikbaar() && z.open.v) { som += *z.open.v; n++; }
    return n ? std::optional<int>((int) std::lround(som / n)) : std::nullopt;
  }
  /// Of minstens een bereikbare zonwering dit kan; zonder argument of er een te bedienen is.
  bool zon_kan(uint8_t wat = 0xFF) const {
    return std::any_of(this->zonwering.begin(), this->zonwering.end(), [&](const Zon &z) { return z.bruikbaar() && z.kan & wat; });
  }
  std::optional<float> doel_nu() const {
    if (this->sleept() && this->scherm_ == Scherm::KLIMAAT) return this->sleep_nu_;
    return this->doel_.v;
  }
  Stand stand() const {
    const uint8_t kan = this->inhoud().thermostaat.kan;
    if (!this->thermostaat_) return Stand::ONBEKEND;
    if (!(kan & (Ding::NEST | Ding::STAND))) return this->doel_.v ? Stand::VERWARMEN : Stand::ONBEKEND;  // kent geen uit
    if (!this->modus_nr_.v || (this->heeft_eco() && !this->eco_.v)) return Stand::ONBEKEND;
    if (this->heeft_eco() && *this->eco_.v > 0.5f) return Stand::ECO;
    return MODI[(int) *this->modus_nr_.v];
  }
  /// De knoppen op de tweede pagina van Klimaat: alleen standen die deze thermostaat heeft.
  std::vector<Stand> standen() const {
    std::vector<Stand> uit;
    for (int m : {1, 2, 3, 4}) if (!this->modus_naam_(m).empty()) uit.push_back(MODI[m]);
    if (this->heeft_eco()) uit.push_back(Stand::ECO);
    if (!this->modus_naam_(0).empty()) uit.push_back(Stand::UIT);
    return uit;
  }
  /// Of vegen de temperatuur instelt. Bij Nest hoort de doeltemperatuur alleen bij verwarmen.
  bool instelbaar() const {
    const Stand s = this->stand();
    return this->doel_.v && (s == Stand::VERWARMEN || (!this->heeft_eco() && (s == Stand::KOELEN || s == Stand::AUTO || s == Stand::AAN)));
  }
  const Bereik &bereik() const { return this->bereik_; }

  bool heeft_eco() const { return this->inhoud().thermostaat.kan & Ding::NEST; }

  bool speelt() const { return this->speelt_.v.value_or(0) > 0.5f; }
  bool speaker() const { return this->speaker_ && this->speelt_.v && this->volume_.v; }
  /// Lengte van het nummer in seconden; 0 als die onbekend is, zoals bij radio.
  int duur() const { return this->duur_; }
  /// Hoeveel seconden van het nummer voorbij zijn. Leeg als dat niet te zeggen is.
  std::optional<int> verstreken() const {
    const auto p = this->positie_();
    if (!p || !this->duur_) return std::nullopt;
    return std::clamp((int) *p, 0, this->duur_);
  }
  int volume_nu() const {
    return (int) std::lround(this->sleept() && this->scherm_ == Scherm::MUZIEK ? this->sleep_nu_ : this->volume_.v.value_or(0));
  }
  int timer_min() const { return this->sleept() && this->scherm_ == Scherm::TIMER ? (int) this->sleep_nu_ : this->timer_min_; }
  bool timer_loopt() const { return this->timer_loopt_; }
  bool timer_klaar() const { return this->timer_klaar_; }
  /// De led op het bord knippert elke seconde: rood bij rook, geel als de timer klaar is. Een tik op het scherm zet hem uit.
  struct Led { bool rood, groen; };
  Led led(uint32_t nu) const {
    const bool aan = nu % 1000 < 500;
    return {aan && (this->rook() || this->timer_klaar_), aan && this->timer_klaar_ && !this->rook()};
  }
  int timer_rest() const {  // seconden
    return this->timer_loopt_ ? (int) ((this->timer_eind_ - this->nu_ + 999) / 1000) : this->timer_min() * 60;
  }
  void update_mislukt(uint32_t nu) {
    this->voortgang = -1;
    this->nu_ = nu;
    this->melding_tot_ = nu + 3000;
  }

  /// Bolletjes op de kleur- of witpagina: alleen lampen die branden. Ze overlappen elkaar niet.
  std::vector<Bol> bollen() const {
    std::vector<Bol> uit;
    if (this->scherm_ != Scherm::LAMPEN || (this->blad() != Blad::KLEUR && this->blad() != Blad::WIT)) return uit;
    const bool wit = this->blad() == Blad::WIT;
    int plek = 0, kolommen = 0;  // vaste kolom per lamp; bij veel lampen dichter op elkaar
    for (auto &l : lampen) kolommen += l.zichtbaar && l.kan & Ding::WIT;
    const int stap = kolommen > 5 ? 180 / (kolommen - 1) : 45;
    for (int i = 0; i < (int) lampen.size(); i++) {
      const Lamp &l = lampen[i];
      if (wit) {
        if (!l.zichtbaar || !(l.kan & Ding::WIT)) continue;
        const int x = 30 + stap * plek++;
        if (l.brandt() && l.warmte.v) uit.push_back({i, x, klem_y(std::lround(*l.warmte.v * HOOG))});
        continue;
      }
      if (!(l.kan & Ding::KLEUR) || !l.brandt() || !l.tint.v || !l.verz.v) continue;
      const float h = *l.tint.v * 2 * PI, r = *l.verz.v * 124;
      const Bol wens{i, klem_x(std::lround(BREED / 2 + std::sin(h) * r)), klem_y(std::lround(HOOG / 2 - std::cos(h) * r))};
      Bol b = wens;
      static constexpr int UITWIJK[][2] = {{0, 0}, {48, 0}, {-48, 0}, {0, 48}, {0, -48}, {48, 48}, {-48, -48}, {-48, 48},
                                           {48, -48}, {96, 0}, {-96, 0}, {0, 96}, {0, -96}};
      for (auto &u : UITWIJK) {
        b = {i, klem_x(wens.x + u[0]), klem_y(wens.y + u[1])};
        if (std::none_of(uit.begin(), uit.end(), [&](const Bol &a) { return std::hypot(a.x - b.x, a.y - b.y) < 40; })) break;
      }
      uit.push_back(b);
    }
    for (auto &b : uit)
      if (b.lamp == this->bol_vast()) b = this->bol_;
    return uit;
  }

  // Aanraken, in schermpunten
  void neer(int x, int y) {
    this->x0_ = this->x_ = x;
    this->y0_ = this->y_ = y;
    this->gebaar_ = Gebaar::TIK;
    if (this->rook() || this->timer_klaar_) return;
    if (this->is_terug_(x, y)) this->gebaar_ = Gebaar::TERUG;  // schuiven telt hier niet: terug lukt altijd
    for (auto &b : this->bollen())
      if (std::hypot(b.x - x, b.y - y) <= 27) {
        this->gebaar_ = Gebaar::BOL_TIK;
        this->bol_ = b;
      }
  }
  void beweeg(int x, int y) {
    this->x_ = x;
    this->y_ = y;
    const int dx = x - this->x0_, dy = this->y0_ - y;
    if (this->gebaar_ == Gebaar::TIK || this->gebaar_ == Gebaar::BOL_TIK) {
      if (std::hypot(dx, dy) < 10 || this->rook() || this->timer_klaar_) return;
      if (this->gebaar_ == Gebaar::BOL_TIK) this->gebaar_ = Gebaar::BOL;
      else if (std::abs(dx) > std::abs(dy)) this->gebaar_ = Gebaar::OPZIJ;
      else this->begin_regel_();
    }
    if (this->gebaar_ == Gebaar::REGEL) {
      const float d = dy / HOOG;
      switch (this->scherm_) {
        case Scherm::LAMPEN: this->sleep_nu_ = dim((int) this->sleep_begin_, d); break;
        case Scherm::KLIMAAT: this->sleep_nu_ = doel(this->sleep_begin_, d, this->bereik_); break;
        case Scherm::ZONWERING: this->sleep_nu_ = paneel::stand((int) this->sleep_begin_, d); break;
        case Scherm::MUZIEK: this->sleep_nu_ = std::clamp(std::round(this->sleep_begin_ + d * 50), 0.0f, 100.0f); break;
        default: this->sleep_nu_ = std::clamp(std::round(this->sleep_begin_ + d * 70), 1.0f, 60.0f);
      }
    }
    if (this->gebaar_ == Gebaar::BOL) {
      this->bol_.y = klem_y(y);
      if (this->blad() == Blad::KLEUR) this->bol_.x = klem_x(x);
    }
  }
  void los(uint32_t nu) {
    this->nu_ = nu;
    const Gebaar g = this->gebaar_;
    if (g == Gebaar::REGEL) this->klaar_met_regel_();
    if (g == Gebaar::BOL) this->klaar_met_bol_();
    this->gebaar_ = Gebaar::GEEN;
    if (g == Gebaar::OPZIJ && std::abs(this->x_ - this->x0_) > 29)
      this->pagina_ = (this->pagina_ + (this->x_ < this->x0_ ? 1 : this->paginas() - 1)) % this->paginas();
    if (g == Gebaar::TERUG || (g == Gebaar::BOL_TIK && this->is_terug_(this->x0_, this->y0_))) this->open(this->vorige_());
    if (g == Gebaar::TIK) this->tik_(this->x0_, this->y0_);
  }

  /// Regelmatig aanroepen: verstuurt de uitgestelde temperatuur en ruimt meldingen op.
  /// epoch: de echte tijd in seconden, of 0 als die nog niet bekend is.
  void klok(uint32_t nu, uint32_t epoch = 0) {
    this->nu_ = nu;
    this->epoch_ = epoch > 1600000000 ? epoch : 0;
    if (this->doel_wacht_ && !this->sleept() && nu - this->doel_op_ >= 1000) {
      this->doel_wacht_ = false;
      this->doel_.laat(*this->doel_.v, nu);
      this->zet_(dev::THERMOSTAAT, "target_temperature", tekst_("%.1f", *this->doel_.v));
    }
    if (nu - this->flow_op_ >= 1500) this->flow_ = -1;
    if (this->timer_loopt_ && (int32_t) (nu - this->timer_eind_) >= 0) {
      this->timer_loopt_ = false;
      this->timer_klaar_ = true;
      this->gebaar_ = Gebaar::GEEN;
    }
    // Zonder dit zou een oude eindtijd na 24 dagen weer in de toekomst lijken te liggen.
    if ((int32_t) (nu - this->rook_weg_tot_) >= 0) this->rook_weg_tot_ = nu;
    if ((int32_t) (nu - this->melding_tot_) >= 0) this->melding_tot_ = nu;
  }

  void uit_homey(int d, const std::string &cap, const std::string &w, uint32_t nu) {
    this->nu_ = nu;
    if (cap == "mislukt") {
      this->melding_tot_ = nu + 3000;
      this->flow_ = -1;
      return;
    }
    const auto ja = janee(w);
    const auto g = getal(w);
    auto vlag = ja ? std::optional<float>(*ja ? 1.0f : 0.0f) : std::nullopt;
    if (d >= dev::CONTACT) {
      if (d - dev::CONTACT >= (int) this->contacten.size()) return;
      auto &open = this->contacten[d - dev::CONTACT].open;
      if (cap == "alarm_contact") open = ja;
      if (cap == "available" && w != "true") open.reset();
    } else if (d >= dev::LAMP && d < dev::LAMP + dev::N_LAMPEN) {
      if (d >= (int) lampen.size()) return;
      Lamp &l = lampen[d];
      if (cap == "available") l.bereikbaar = w == "true";
      if (cap == "onoff") l.aan.uit_homey(vlag, nu);
      if (cap == "dim") l.dim.uit_homey(g ? std::optional<float>(*g * 100) : std::nullopt, nu);
      if (cap == "light_hue") l.tint.uit_homey(g, nu);
      if (cap == "light_saturation") l.verz.uit_homey(g, nu);
      if (cap == "light_temperature") l.warmte.uit_homey(g, nu);
    } else if (d >= dev::ZON && d < dev::ZON + dev::N_ZON) {
      if (d - dev::ZON >= (int) this->zonwering.size()) return;
      Zon &z = this->zonwering[d - dev::ZON];
      if (cap == "available") z.bereikbaar = w == "true";
      if (cap == "windowcoverings_set" && z.kan & Ding::POSITIE) z.open.uit_homey(g ? std::optional<float>(*g * 100) : std::nullopt, nu);
      if (cap == "windowcoverings_closed" && !(z.kan & Ding::POSITIE)) z.open.uit_homey(ja ? std::optional<float>(*ja ? 0 : 100) : std::nullopt, nu);
      // Alleen omhoog en omlaag: dan is de laatste richting alles wat we weten. Stil zegt niets.
      if (cap == "windowcoverings_state" && z.kan == Ding::RICHTING && (w == "up" || w == "down")) z.open.uit_homey(w == "up" ? 100 : 0, nu);
    } else if (d == dev::THERMOMETER) {
      if (cap == "measure_temperature") this->binnen = g;
      if (cap == "available" && w != "true") this->binnen.reset();
    } else if (d == dev::THERMOSTAAT) {
      if (cap == "available") {
        this->thermostaat_ = w == "true";
        if (!this->thermostaat_) this->binnen.reset();
      }
      if (cap == "target_temperature" && !this->doel_wacht_) this->doel_.uit_homey(g, nu);
      if (cap == "measure_temperature") this->binnen = g;
      if (cap == "measure_humidity") this->vocht = g;
      if (cap == "nest_thermostat_hvac") { this->verwarmt = w == "heating"; this->koelt = w == "cooling"; }
      if (cap == "target_temperature.min" || cap == "target_temperature.max" || cap == "target_temperature.step") this->zet_bereik_(cap.substr(19), g);
      if (cap == "nest_thermostat_eco") this->eco_.uit_homey(vlag, nu);
      const std::string stand_van = this->heeft_eco() ? "nest_thermostat_mode" : "thermostat_mode";
      if (cap == stand_van + ".values") this->zet_standen_(w);
      if (cap == stand_van) {
        const int m = modus_(w);
        if (w != "null") this->modusnaam_[m] = w;  // wat hij meldt kan hij ook, wat zijn lijst ook zegt
        this->modus_nr_.uit_homey(w == "null" ? std::nullopt : std::optional<float>(m), nu);
      }
    } else if (d == dev::MUZIEK) {
      if (cap == "available") this->speaker_ = w == "true";
      if (cap == "speaker_playing") {
        this->houd_positie_();
        this->speelt_.uit_homey(vlag, nu);
      }
      if (cap == "speaker_duration") this->duur_ = g ? std::clamp((int) *g, 0, 86400) : 0;
      if (cap == "positie") {
        float s;
        long long op;  // een bericht dat we al hadden zegt niets nieuws
        if (std::sscanf(w.c_str(), "%f %lld", &s, &op) == 2 && s >= 0 && op != this->pos_bericht_) {
          this->pos_bericht_ = op;
          this->pos_ = s;
          this->pos_op_ = (uint32_t) (op / 1000);
        }
      }
      if (cap == "volume_set") this->volume_.uit_homey(g ? std::optional<float>(*g * 100) : std::nullopt, nu);
      if (cap == "speaker_track") this->nummer = w == "null" ? "" : w;
      if (cap == "speaker_artist") this->artiest = w == "null" ? "" : w;
    } else if (d == dev::WEER) {
      if (cap == "available" && w != "true") this->weer = {};
      if (cap == "temperature") this->weer.temp = g;
      if (cap == "state") this->weer.tekst = w;
      if (cap == "iconId") {
        this->weer.beeld = weerbeeld(w);
        this->weer.nacht = w.find("night") != std::string::npos;
      }
      if (cap.size() > 5 && cap.compare(0, 3, "uur") == 0 && cap[4] == '.' && cap[3] >= '0' && cap[3] < '5') {
        auto &u = this->weer.uren[cap[3] - '0'];
        const std::string wat = cap.substr(5);
        if (wat == "time") u.tijd = std::strtoul(w.c_str(), nullptr, 10);
        if (wat == "temperature") u.temp = g;
        if (wat == "iconId") u.beeld = weerbeeld(w);
      }
      if (cap.size() > 5 && cap.compare(0, 3, "dag") == 0 && cap[4] == '.' && cap[3] >= '0' && cap[3] < '6') {
        auto &dag = this->weer.dagen[cap[3] - '0'];
        const std::string wat = cap.substr(5);
        if (wat == "time") dag.tijd = std::strtoul(w.c_str(), nullptr, 10);
        if (wat == "temperatureMin") dag.min = g;
        if (wat == "temperatureMax") dag.max = g;
        if (wat == "iconId") dag.beeld = weerbeeld(w);
      }
    } else if (d >= dev::ROOK) {
      if (d - dev::ROOK >= (int) this->melders.size()) return;
      Melder &m = this->melders[d - dev::ROOK];
      if (cap == "available") m.weg = w != "true";
      if (cap == "measure_battery") m.batterij = g;
      if (cap == "alarm_battery") m.zwak = ja.value_or(false);
      if (cap != "alarm_smoke" || !ja) return;
      bool &rook = m.rook;
      // Valt de melder weg tijdens een alarm, dan blijft het alarm staan.
      if (*ja && !rook) {
        this->rook_weg_tot_ = nu;
        this->gebaar_ = Gebaar::GEEN;
      }
      rook = *ja;
    }
  }

  std::vector<Opdracht> ophalen() {
    std::vector<Opdracht> uit;
    uit.swap(this->uit_rij_);
    return uit;
  }

 protected:
  enum class Gebaar : uint8_t { GEEN, TIK, TERUG, BOL_TIK, BOL, REGEL, OPZIJ, NIETS };
  /// Het pijltje linksboven, ruim genomen. Schermen met een vraag hebben hun eigen knop onderaan.
  bool is_terug_(int x, int y) const {
    int tot = 66;
    switch (this->scherm_) {
      case Scherm::SLAAP: case Scherm::UPDATE: case Scherm::OPNIEUW: return false;
      case Scherm::LAMPEN: if (this->blad() == Blad::LIJST) tot = LAMP_Y; break;
      case Scherm::ZONWERING: if (this->pagina_ > 0) tot = LAMP_Y; break;
      case Scherm::MELDERS: case Scherm::LICHT: case Scherm::FLOWS: case Scherm::PANEEL: case Scherm::RUIMTE: case Scherm::KEUZE: tot = RIJ_Y; break;
      default: break;
    }
    return x < 70 && y < tot;
  }
  Scherm vorige_() const {
    const bool menu = this->scherm_ == Scherm::MELDERS || this->scherm_ == Scherm::LICHT || (this->scherm_ == Scherm::RUIMTE && !this->ruimte().empty());
    return menu ? Scherm::PANEEL : Scherm::START;
  }

  // Standen van een thermostaat. Het nummer staat in modus_nr_, de naam zoals Homey hem noemt in modusnaam_.
  static constexpr Stand MODI[] = {Stand::UIT, Stand::VERWARMEN, Stand::KOELEN, Stand::AUTO, Stand::AAN};
  static int modus_(const std::string &w) {
    if (w == "off") return 0;
    if (w == "heat") return 1;
    if (w == "cool") return 2;
    return w == "auto" || w == "heatcool" || w == "heat_cool" ? 3 : 4;
  }
  std::string modus_naam_(int m) const {
    if (!this->modusnaam_[m].empty()) return this->modusnaam_[m];
    // Nest noemt altijd ook koelen, ook bij een gewone cv. Daarom daar pas nadat hij een keer zo stond.
    const bool gewoon = !this->standen_bekend_ || this->heeft_eco();
    return gewoon && m == 0 ? "off" : gewoon && m == 1 ? "heat" : "";
  }
  void zet_standen_(const std::string &lijst) {  // "off,heat,"
    if (this->heeft_eco()) return;
    this->standen_bekend_ = true;
    for (size_t a = 0, b; (b = lijst.find(',', a)) != std::string::npos; a = b + 1) {
      const std::string w = lijst.substr(a, b - a);
      std::string &naam = this->modusnaam_[modus_(w)];
      if (naam.empty() && modus_(w) != 4) naam = w;  // drogen of ventileren krijgt geen knop
    }
  }
  void zet_bereik_(const std::string &wat, std::optional<float> g) {
    if (!g) return;
    Bereik b = this->bereik_;
    if (wat == "min") b.min = *g;
    if (wat == "max") b.max = *g;
    if (wat == "step") b.stap = *g >= 1 ? 1 : 0.5f;  // fijner dan een half kan het scherm niet tonen
    if (b.klopt()) this->bereik_ = b;
  }
  /// Stuurt zonwering naar 0 tot 100 procent open, op de manier die hij kent.
  void zet_zon_(int i, float open) {
    Zon &z = this->zonwering[i];
    const int d = dev::ZON + i;
    if (z.kan & Ding::POSITIE) this->zet_(d, "windowcoverings_set", tekst_("%.2f", open / 100));
    else if (z.kan & Ding::RICHTING) this->zet_(d, "windowcoverings_state", open >= 50 ? "\"up\"" : "\"down\"");
    else this->zet_(d, "windowcoverings_closed", open >= 50 ? "false" : "true");
    z.open.laat(z.kan & Ding::POSITIE ? open : open >= 50 ? 100 : 0, this->nu_);
  }

  static int blz_(size_t aantal, int per) { return (int) ((aantal + per - 1) / per); }
  std::vector<Blad> bladen_() const {
    const auto z = this->zicht_lampen();
    auto kan = [&](uint8_t wat) { return std::any_of(z.begin(), z.end(), [&](int i) { return lampen[i].kan & wat; }); };
    std::vector<Blad> uit{Blad::KNOP};
    if (kan(Ding::KLEUR)) uit.push_back(Blad::KLEUR);
    if (kan(Ding::WIT)) uit.push_back(Blad::WIT);
    uit.insert(uit.end(), blz_(z.size(), LAMP_N), Blad::LIJST);
    return uit;
  }
  std::vector<std::pair<const char *, const std::vector<Ding> *>> vinklijsten_() const {
    const Inhoud &i = this->inhoud();
    return {{"Lampen", &i.lampen}, {"Zonwering", &i.zonwering}, {"Flows", &i.flows}, {"Deuren en ramen", &i.contacten}};
  }
  bool rook_aan_() const { return std::any_of(this->melders.begin(), this->melders.end(), [](const Melder &m) { return m.rook; }); }

  /// Een of twee letters voor in een bolletje: "Tv-meubel links" wordt "TL". Dubbel krijgt een nummer.
  std::string letters_(const std::string &naam) const {
    std::vector<std::string> woord;
    bool nieuw = true;
    for (size_t i = 0; i < naam.size();) {
      const unsigned char c = naam[i];
      const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
      if (c < 0x80 && !std::isalnum(c)) nieuw = true;
      else {
        if (nieuw) woord.push_back(c >= 'a' && c <= 'z' ? std::string(1, (char) (c - 32)) : naam.substr(i, n));
        nieuw = false;
      }
      i += n;
    }
    const std::string k = woord.empty() ? "?" : woord.size() == 1 ? woord[0] : woord.front() + woord.back();
    auto bezet = [&](const std::string &s) { return std::any_of(lampen.begin(), lampen.end(), [&](const Lamp &l) { return l.kort == s; }); };
    std::string r = k;
    for (int nr = 2; bezet(r); nr++) r = woord.empty() ? std::to_string(nr) : woord[0] + std::to_string(nr);
    return r;
  }

  std::optional<float> positie_() const {
    if (this->pos_bericht_ < 0 || !this->epoch_) return std::nullopt;
    return this->pos_ + (this->speelt() && this->epoch_ > this->pos_op_ ? this->epoch_ - this->pos_op_ : 0);
  }
  /// Voor pauze of verder spelen: vanaf hier tellen we opnieuw.
  void houd_positie_() {
    if (const auto p = this->positie_()) {
      this->pos_ = *p;
      this->pos_op_ = this->epoch_;
    }
  }

  static int klem_x(long x) { return (int) std::clamp(x, 24L, 216L); }
  static int klem_y(long y) { return (int) std::clamp(y, 24L, 296L); }
  static std::string tekst_(const char *vorm, float v) {
    char s[16];
    std::snprintf(s, sizeof(s), vorm, v);
    return s;
  }
  void zet_(int dev, const char *cap, std::string json) { this->uit_rij_.push_back({Opdracht::ZET, dev, cap, std::move(json)}); }
  void schakel_(int i, bool aan) {
    lampen[i].aan.laat(aan, this->nu_);
    this->zet_(i, "onoff", aan ? "true" : "false");
  }

  void begin_regel_() {
    this->gebaar_ = Gebaar::NIETS;
    if (this->pagina_ != 0 && this->scherm_ != Scherm::MUZIEK) return;  // het volume werkt ook bij de hoes
    if (this->scherm_ == Scherm::LAMPEN && this->lampen_bekend()) this->sleep_begin_ = this->groep_dim();
    else if (this->scherm_ == Scherm::KLIMAAT && this->instelbaar()) this->sleep_begin_ = *this->doel_.v;
    else if (this->scherm_ == Scherm::ZONWERING && this->zon_kan(Ding::POSITIE)) this->sleep_begin_ = this->zon_stand().value_or(0);
    else if (this->scherm_ == Scherm::MUZIEK && this->speaker()) this->sleep_begin_ = *this->volume_.v;
    else if (this->scherm_ == Scherm::TIMER && !this->timer_loopt_) this->sleep_begin_ = this->timer_min_;
    else return;
    this->sleep_nu_ = this->sleep_begin_;
    this->gebaar_ = Gebaar::REGEL;
  }
  void klaar_met_regel_() {
    if (this->scherm_ == Scherm::TIMER) {
      this->timer_min_ = (int) this->sleep_nu_;
      return;
    }
    if (this->scherm_ == Scherm::MUZIEK) {
      this->volume_.laat(this->sleep_nu_, this->nu_);
      this->zet_(dev::MUZIEK, "volume_set", tekst_("%.2f", this->sleep_nu_ / 100));
      return;
    }
    if (this->scherm_ == Scherm::ZONWERING) {
      for (int i = 0; i < (int) this->zonwering.size(); i++) {
        const Zon &z = this->zonwering[i];
        // Wat geen tussenstand kent beweegt alleen mee als je helemaal open of dicht kiest.
        if (z.bruikbaar() && (z.kan & Ding::POSITIE || this->sleep_nu_ <= 0 || this->sleep_nu_ >= 100)) this->zet_zon_(i, this->sleep_nu_);
      }
      return;
    }
    if (this->scherm_ == Scherm::KLIMAAT) {
      this->doel_.laat(this->sleep_nu_, this->nu_);
      this->doel_wacht_ = true;  // Nest beperkt het aantal opdrachten, dus even wachten op een volgende veeg
      this->doel_op_ = this->nu_;
      return;
    }
    const bool alles = !this->iets_aan();
    for (int i = 0; i < (int) lampen.size(); i++) {
      Lamp &l = lampen[i];
      if (!l.bruikbaar() || (!alles && !l.brandt())) continue;
      if (l.kan & Ding::DIM) {
        l.dim.laat(this->sleep_nu_, this->nu_);
        this->zet_(i, "dim", tekst_("%.2f", this->sleep_nu_ / 100));
      }
      if (alles) this->schakel_(i, true);
    }
  }
  void klaar_met_bol_() {
    Lamp &l = lampen[this->bol_.lamp];
    const int i = this->bol_.lamp;
    if (this->blad() == Blad::KLEUR) {
      const HS k = kleur(this->bol_.x, this->bol_.y);
      l.tint.laat(k.h, this->nu_);
      l.verz.laat(k.s, this->nu_);
      if (l.kan & Ding::MODUS) this->zet_(i, "light_mode", "\"color\"");
      this->zet_(i, "light_hue", tekst_("%.3f", k.h));
      this->zet_(i, "light_saturation", tekst_("%.3f", k.s));
    } else {
      l.warmte.laat(wit(this->bol_.y), this->nu_);
      if (l.kan & Ding::MODUS) this->zet_(i, "light_mode", "\"temperature\"");
      this->zet_(i, "light_temperature", tekst_("%.3f", *l.warmte.v));
    }
  }

  void tik_(int x, int y) {
    if (this->rook()) {
      this->rook_weg_tot_ = this->nu_ + 120000;
      return;
    }
    if (this->timer_klaar_) {
      this->timer_klaar_ = false;
      return;
    }
    const bool midden = (this->pagina_ == 0 && this->scherm_ == Scherm::LAMPEN) || this->scherm_ == Scherm::KLIMAAT ||
                        (this->pagina_ == 0 && this->scherm_ == Scherm::ZONWERING) ||
                        (this->pagina_ == 0 && this->scherm_ == Scherm::MUZIEK) || this->scherm_ == Scherm::TIMER;
    if (midden && y < 90 && x >= 70 && x < 170) {  // het ronde icoon werkt ook als terug
      this->open(Scherm::START);
      return;
    }
    switch (this->scherm_) {
      case Scherm::LAMPEN:
        if (this->pagina_ == 0 && std::hypot(x - 120, y - 169) <= 60) {
          const bool aan = !this->iets_aan();
          for (int i = 0; i < (int) lampen.size(); i++)
            if (lampen[i].bruikbaar() && lampen[i].brandt() != aan) this->schakel_(i, aan);
        }
        if (this->blad() == Blad::LIJST) {
          const auto rijen = this->op_pagina(this->zicht_lampen(), LAMP_N, this->lijst_pagina());
          if (const int r = rij_(y, LAMP_Y, LAMP_H, rijen.size()); r >= 0 && lampen[rijen[r]].bruikbaar())
            this->schakel_(rijen[r], !lampen[rijen[r]].brandt());
        }
        break;
      case Scherm::KLIMAAT:
        if (this->pagina_ == 1 && this->stand() != Stand::ONBEKEND) {
          const auto keus = this->standen();
          const int k = knop_op(x, y, (int) keus.size());
          if (k < 0) break;
          if (keus[k] == Stand::ECO) {  // Eco aan of uit
            const bool eco = *this->eco_.v <= 0.5f;
            this->eco_.laat(eco, this->nu_);
            this->zet_(dev::THERMOSTAAT, "nest_thermostat_eco", eco ? "true" : "false");
            break;
          }
          const int m = (int) (std::find(std::begin(MODI), std::end(MODI), keus[k]) - std::begin(MODI));
          this->modus_nr_.laat(m, this->nu_);
          if (this->heeft_eco() && m != 0) {
            if (*this->eco_.v > 0.5f) this->zet_(dev::THERMOSTAAT, "nest_thermostat_eco", "false");
            this->eco_.laat(0, this->nu_);
          }
          this->zet_(dev::THERMOSTAAT, this->heeft_eco() ? "nest_thermostat_mode" : "thermostat_mode", "\"" + this->modus_naam_(m) + "\"");
        }
        break;
      case Scherm::ZONWERING: {
        if (this->pagina_ > 0) {
          const auto rijen = this->op_pagina(this->zicht_zon(), LAMP_N, this->pagina_ - 1);
          if (const int r = rij_(y, LAMP_Y, LAMP_H, rijen.size()); r >= 0 && this->zonwering[rijen[r]].bruikbaar())
            this->zet_zon_(rijen[r], this->zonwering[rijen[r]].open.v.value_or(0) >= 50 ? 0 : 100);
          break;
        }
        if (!this->zon_kan()) break;
        const bool stop = this->zon_kan(Ding::RICHTING);  // Open, eventueel Stop, Dicht
        const int k = knop_op(x, y, stop ? 3 : 2);
        if (k < 0) break;
        for (int i = 0; i < (int) this->zonwering.size(); i++) {
          const Zon &z = this->zonwering[i];
          if (!z.bruikbaar()) continue;
          if (stop && k == 1) {
            if (z.kan & Ding::RICHTING) this->zet_(dev::ZON + i, "windowcoverings_state", "\"idle\"");
          } else {
            this->zet_zon_(i, k == 0 ? 100 : 0);
          }
        }
        break;
      }
      case Scherm::MOODS:
        if (x >= MOOD_X && x < MOOD_X + 3 * MOOD_B && y >= MOOD_Y && y < MOOD_Y + 2 * MOOD_H) {
          const int i = this->pagina_ * MOOD_N + (y - MOOD_Y) / MOOD_H * 3 + (x - MOOD_X) / MOOD_B;
          if (i >= (int) this->inhoud().moods.size()) break;
          this->mood_ = i;
          this->uit_rij_.push_back({Opdracht::MOOD, this->mood_, "", ""});
        } else if (y >= 236 && y < 294 && this->inhoud().slaap) {
          this->open(Scherm::SLAAP);
        }
        break;
      case Scherm::SLAAP:
        if (y >= 188 && y < 245) {
          this->uit_rij_.push_back({Opdracht::FLOW, dev::SLAAP, "", ""});
          this->mood_ = -1;
          this->open(Scherm::START);
        } else if (y >= 248) {
          this->open(Scherm::MOODS);
        }
        break;
      case Scherm::MUZIEK:
        if (!this->speaker() || this->pagina_ != 0 || y < 105 || y > 205) break;
        if (x < 75) this->zet_(dev::MUZIEK, "speaker_prev", "true");
        else if (x > 165) this->zet_(dev::MUZIEK, "speaker_next", "true");
        else {
          this->houd_positie_();
          this->speelt_.laat(!this->speelt(), this->nu_);
          this->zet_(dev::MUZIEK, "speaker_playing", this->speelt() ? "true" : "false");
        }
        break;
      case Scherm::TIMER:
        if (!this->timer_loopt_ && y >= 190 && y < 240 && x >= 30 && x < 210) {
          static constexpr int SNEL[] = {5, 10, 25};
          this->timer_min_ = SNEL[(x - 30) / 60];
          break;
        }
        if (this->timer_loopt_ ? std::hypot(x - 120, y - 240) > 40 : y < 242 || x < 50 || x > 190) break;
        this->timer_loopt_ = !this->timer_loopt_;
        this->timer_eind_ = this->nu_ + this->timer_min_ * 60000u;
        break;
      case Scherm::FLOWS: {
        const auto rijen = this->op_pagina(this->zicht_flows(), RIJ_N, this->pagina_);
        const int r = rij_(y, RIJ_Y, RIJ_H, rijen.size());
        if (r < 0) break;
        this->flow_ = rijen[r];
        this->flow_op_ = this->nu_;
        this->uit_rij_.push_back({Opdracht::FLOW, this->flow_, "", ""});
        break;
      }
      case Scherm::PANEEL: {
        const int eerste = this->pagina_ * RIJ_N, r = rij_(y, RIJ_Y, RIJ_H, std::min<size_t>(RIJ_N, std::size(PANEEL_RIJEN) - eerste));
        if (r >= 0) this->open(PANEEL_RIJEN[eerste + r]);
        break;
      }
      case Scherm::LICHT:
        if (const int r = rij_(y, RIJ_Y, RIJ_H, 3); r >= 0) {
          this->licht_keuze = (Licht) r;
          this->uit_rij_.push_back({Opdracht::LICHT, r, "", ""});
        }
        break;
      case Scherm::RUIMTE: {
        if (this->wacht_op_) break;
        const auto rijen = this->op_pagina(this->inhoud().ruimtes, RIJ_N, this->pagina_);
        const int r = rij_(y, RIJ_Y, RIJ_H, rijen.size());
        if (r < 0) break;
        this->gevraagd_ = true;
        if (rijen[r].id == this->inhoud().id) {
          this->open(Scherm::KEUZE);
          break;
        }
        this->gekozen_ = rijen[r].id;
        this->wacht_op_ = true;
        this->pagina_ = 0;
        this->uit_rij_.push_back({Opdracht::RUIMTE, 0, this->gekozen_, ""});
        break;
      }
      case Scherm::KEUZE: {
        const auto v = this->vinkpagina();
        const int r = rij_(y, RIJ_Y, RIJ_H, v.rijen.size());
        if (r < 0) break;
        const uint32_t k = esphome::homey::kenmerk(v.rijen[r]->id);
        const auto er = std::find(this->vinkjes_.begin(), this->vinkjes_.end(), k);
        if (er != this->vinkjes_.end()) this->vinkjes_.erase(er);
        else this->vinkjes_.push_back(k);
        const Inhoud &in = this->inhoud();
        for (size_t i = 0; i < lampen.size(); i++) lampen[i].zichtbaar = this->aangevinkt(in.lampen[i]);
        for (size_t i = 0; i < zonwering.size(); i++) zonwering[i].zichtbaar = this->aangevinkt(in.zonwering[i]);
        for (size_t i = 0; i < contacten.size(); i++) contacten[i].zichtbaar = this->aangevinkt(in.contacten[i]);
        this->uit_rij_.push_back({Opdracht::VINK, 0, v.rijen[r]->id, ""});
        break;
      }
      case Scherm::OPNIEUW:
        if (y >= 188 && y < 245) this->uit_rij_.push_back({Opdracht::OPNIEUW, 0, "", ""});
        else if (y >= 248) this->open(Scherm::PANEEL);
        break;
      case Scherm::UPDATE:
        if (this->voortgang >= 0) break;
        if (y >= 188 && y < 245 && !this->update_versie.empty()) {
          this->voortgang = 0;
          this->uit_rij_.push_back({Opdracht::UPDATE, 0, "", ""});
        } else if (y >= 248) {
          this->open(Scherm::START);
        }
        break;
      default: break;
    }
  }

  static int rij_(int y, int boven, int hoog, size_t aantal) {
    const int r = y < boven ? -1 : (y - boven) / hoog;
    return r < (int) aantal ? r : -1;
  }

  std::shared_ptr<const Inhoud> inhoud_;
  std::vector<uint32_t> vinkjes_;
  std::string gekozen_;  // gekozen ruimte
  std::array<std::string, 5> modusnaam_{};
  bool standen_bekend_ = false;
  Bereik bereik_{};
  bool wacht_op_ = false, gevraagd_ = false;
  Scherm scherm_ = Scherm::START;
  int pagina_ = 0, mood_ = -1, flow_ = -1;
  uint32_t flow_op_ = 0;
  Gebaar gebaar_ = Gebaar::GEEN;
  int x0_ = 0, y0_ = 0, x_ = 0, y_ = 0;
  float sleep_begin_ = 0, sleep_nu_ = 0;
  Bol bol_{-1, 0, 0};
  Waarde doel_, eco_, modus_nr_, speelt_, volume_;
  bool speaker_ = false, timer_loopt_ = false, timer_klaar_ = false;
  int timer_min_ = 15;
  uint32_t timer_eind_ = 0;
  int duur_ = 0;
  float pos_ = 0;              // seconden in het nummer
  uint32_t pos_op_ = 0;        // wanneer dat zo was
  long long pos_bericht_ = -1; // tijdstip van het laatste bericht van Homey
  uint32_t epoch_ = 0;
  bool thermostaat_ = false, doel_wacht_ = false;
  uint32_t nu_ = 0, doel_op_ = 0, rook_weg_tot_ = 0, melding_tot_ = 0;
  std::vector<Opdracht> uit_rij_;
};

}  // namespace paneel
