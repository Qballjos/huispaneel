#pragma once
// Wat het paneel doet als je veegt of tikt. Zonder ESPHome en LVGL, zodat tests/run.sh het kan testen.
// Schermmaten staan hier en in schermen.h; verander ze samen.
#include <cstdio>
#include <vector>
#include "paneel.h"

namespace paneel {

enum class Scherm : uint8_t { START, LAMPEN, KLIMAAT, MOODS, SLAAP, MUZIEK, WEER, TIMER, UPDATE, FLOWS };
enum class Weerbeeld : uint8_t { ZON, MAAN, HALF, WOLK, REGEN, SNEEUW };
enum class Stand : uint8_t { ONBEKEND, VERWARMEN, ECO, UIT };

struct Opdracht {
  enum Soort : uint8_t { ZET, MOOD, FLOW, UPDATE } soort;
  int nr;  // apparaat (zelfde volgorde als homey::Dev), mood of flow
  std::string cap, json;
};

struct Lamp {
  const char *naam;
  bool kleur, wit;  // kan kleuren tonen, kan warm en koel wit tonen
  bool bereikbaar = false;
  Waarde aan{}, dim{}, tint{}, verz{}, warmte{};
  bool bruikbaar() const { return bereikbaar && aan.v.has_value(); }
  bool brandt() const { return bruikbaar() && *aan.v > 0.5f; }
};

struct Bol { int lamp, x, y; };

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
  static constexpr int LAMPEN = 6, THERMOSTAAT = 6, ROOK = 7, MUZIEK = 11, WEER = 12, N_MOODS = 6;
  static constexpr int RIJ_Y = 46, RIJ_H = 43;                       // lijst met lampen
  static constexpr int FLOW_Y = 58, FLOW_H = 47, N_FLOWS = 5;         // lijst met flows van de woonkamer
  static constexpr int MOOD_X = 12, MOOD_Y = 50, MOOD_B = 72, MOOD_H = 88;

  std::array<Lamp, LAMPEN> lampen{{{"Hanglamp", false, true}, {"Woonkamer midden", true, true},
                                  {"Woonkamer links", true, true}, {"Tv-meubel lamp", false, false},
                                  {"Tv-meubel strip", true, true}, {"Schilderij spot", true, true}}};
  std::optional<float> binnen, vocht;
  bool verwarmt = false;
  Weer weer;
  std::string nummer, artiest;
  std::string update_versie;  // leeg: niets nieuws
  int voortgang = -1;         // bijwerken bezig, in procenten

  Scherm scherm() const { return this->scherm_; }
  int pagina() const { return this->pagina_; }
  int paginas() const {
    switch (this->scherm_) {
      case Scherm::LAMPEN: return 4;
      case Scherm::WEER: return 3;  // nu, per uur, per dag
      case Scherm::KLIMAAT: case Scherm::MUZIEK: return 2;
      default: return 1;
    }
  }
  /// Bij deze schermen gaat het paneel niet vanzelf naar de klok.
  bool blijft_aan() const { return this->scherm_ == Scherm::TIMER || this->scherm_ == Scherm::MUZIEK; }
  int mood() const { return this->mood_; }
  /// Welke rij net is aangetikt, of -1.
  int flow_gestart() const { return this->flow_; }
  /// Er wordt nu op- of neergeveegd om iets in te stellen.
  bool sleept() const { return this->gebaar_ == Gebaar::REGEL; }
  int bol_vast() const { return this->gebaar_ == Gebaar::BOL ? this->bol_.lamp : -1; }
  bool rook() const { return this->rook_ && (int32_t) (this->nu_ - this->rook_weg_tot_) >= 0; }
  std::string melding() const { return (int32_t) (this->nu_ - this->melding_tot_) < 0 ? "Niet gelukt" : ""; }

  void open(Scherm s) {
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
  std::optional<float> doel_nu() const {
    if (this->sleept() && this->scherm_ == Scherm::KLIMAAT) return this->sleep_nu_;
    return this->doel_.v;
  }
  Stand stand() const {
    if (!this->thermostaat_ || !this->uit_.v || !this->eco_.v) return Stand::ONBEKEND;
    if (*this->eco_.v > 0.5f) return Stand::ECO;
    return *this->uit_.v > 0.5f ? Stand::UIT : Stand::VERWARMEN;
  }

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
    if (this->scherm_ != Scherm::LAMPEN || (this->pagina_ != 1 && this->pagina_ != 2)) return uit;
    int plek = 0;
    for (int i = 0; i < LAMPEN; i++) {
      const Lamp &l = lampen[i];
      if (this->pagina_ == 2) {
        if (!l.wit) continue;
        const int x = 30 + 45 * plek++;  // vaste kolom per lamp
        if (l.brandt() && l.warmte.v) uit.push_back({i, x, klem_y(std::lround(*l.warmte.v * HOOG))});
        continue;
      }
      if (!l.kleur || !l.brandt() || !l.tint.v || !l.verz.v) continue;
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
        case Scherm::KLIMAAT: this->sleep_nu_ = doel(this->sleep_begin_, d); break;
        case Scherm::MUZIEK: this->sleep_nu_ = std::clamp(std::round(this->sleep_begin_ + d * 50), 0.0f, 100.0f); break;
        default: this->sleep_nu_ = std::clamp(std::round(this->sleep_begin_ + d * 70), 1.0f, 60.0f);
      }
    }
    if (this->gebaar_ == Gebaar::BOL) {
      this->bol_.y = klem_y(y);
      if (this->pagina_ == 1) this->bol_.x = klem_x(x);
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
    if (g == Gebaar::TERUG || (g == Gebaar::BOL_TIK && this->is_terug_(this->x0_, this->y0_))) this->open(Scherm::START);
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
      this->zet_(THERMOSTAAT, "target_temperature", tekst_("%.1f", *this->doel_.v));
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

  void uit_homey(int dev, const std::string &cap, const std::string &w, uint32_t nu) {
    this->nu_ = nu;
    if (cap == "mislukt") {
      this->melding_tot_ = nu + 3000;
      this->flow_ = -1;
      return;
    }
    const auto ja = janee(w);
    const auto g = getal(w);
    auto vlag = ja ? std::optional<float>(*ja ? 1.0f : 0.0f) : std::nullopt;
    if (dev >= 0 && dev < LAMPEN) {
      Lamp &l = lampen[dev];
      if (cap == "available") l.bereikbaar = w == "true";
      if (cap == "onoff") l.aan.uit_homey(vlag, nu);
      if (cap == "dim") l.dim.uit_homey(g ? std::optional<float>(*g * 100) : std::nullopt, nu);
      if (cap == "light_hue") l.tint.uit_homey(g, nu);
      if (cap == "light_saturation") l.verz.uit_homey(g, nu);
      if (cap == "light_temperature") l.warmte.uit_homey(g, nu);
    } else if (dev == THERMOSTAAT) {
      if (cap == "available") this->thermostaat_ = w == "true";
      if (cap == "target_temperature" && !this->doel_wacht_) this->doel_.uit_homey(g, nu);
      if (cap == "measure_temperature") this->binnen = g;
      if (cap == "measure_humidity") this->vocht = g;
      if (cap == "nest_thermostat_hvac") this->verwarmt = w == "heating";
      if (cap == "nest_thermostat_eco") this->eco_.uit_homey(vlag, nu);
      if (cap == "nest_thermostat_mode")
        this->uit_.uit_homey(w == "null" ? std::nullopt : std::optional<float>(w == "off" ? 1.0f : 0.0f), nu);
    } else if (dev == MUZIEK) {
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
    } else if (dev == WEER) {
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
        auto &d = this->weer.dagen[cap[3] - '0'];
        const std::string wat = cap.substr(5);
        if (wat == "time") d.tijd = std::strtoul(w.c_str(), nullptr, 10);
        if (wat == "temperatureMin") d.min = g;
        if (wat == "temperatureMax") d.max = g;
        if (wat == "iconId") d.beeld = weerbeeld(w);
      }
    } else if (dev == ROOK && cap == "alarm_smoke" && ja) {
      // Valt de melder weg tijdens een alarm, dan blijft het alarm staan.
      if (*ja && !this->rook_) {
        this->rook_weg_tot_ = nu;
        this->gebaar_ = Gebaar::GEEN;
      }
      this->rook_ = *ja;
    }
  }

  std::vector<Opdracht> ophalen() {
    std::vector<Opdracht> uit;
    uit.swap(this->uit_rij_);
    return uit;
  }

 protected:
  enum class Gebaar : uint8_t { GEEN, TIK, TERUG, BOL_TIK, BOL, REGEL, OPZIJ, NIETS };
  /// Het pijltje linksboven, ruim genomen. Welterusten en bijwerken hebben hun eigen knop onderaan.
  bool is_terug_(int x, int y) const {
    const bool lijst = this->scherm_ == Scherm::LAMPEN && this->pagina_ == 3;
    return this->scherm_ != Scherm::SLAAP && this->scherm_ != Scherm::UPDATE && x < 70 && y < (lijst ? RIJ_Y : this->scherm_ == Scherm::FLOWS ? FLOW_Y : 66);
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
    else if (this->scherm_ == Scherm::KLIMAAT && this->stand() == Stand::VERWARMEN && this->doel_.v) this->sleep_begin_ = *this->doel_.v;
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
      this->zet_(MUZIEK, "volume_set", tekst_("%.2f", this->sleep_nu_ / 100));
      return;
    }
    if (this->scherm_ == Scherm::KLIMAAT) {
      this->doel_.laat(this->sleep_nu_, this->nu_);
      this->doel_wacht_ = true;  // Nest beperkt het aantal opdrachten, dus even wachten op een volgende veeg
      this->doel_op_ = this->nu_;
      return;
    }
    const bool alles = !this->iets_aan();
    for (int i = 0; i < LAMPEN; i++) {
      Lamp &l = lampen[i];
      if (!l.bruikbaar() || (!alles && !l.brandt())) continue;
      l.dim.laat(this->sleep_nu_, this->nu_);
      this->zet_(i, "dim", tekst_("%.2f", this->sleep_nu_ / 100));
      if (alles) this->schakel_(i, true);
    }
  }
  void klaar_met_bol_() {
    Lamp &l = lampen[this->bol_.lamp];
    const int i = this->bol_.lamp;
    if (this->pagina_ == 1) {
      const HS k = kleur(this->bol_.x, this->bol_.y);
      l.tint.laat(k.h, this->nu_);
      l.verz.laat(k.s, this->nu_);
      this->zet_(i, "light_mode", "\"color\"");
      this->zet_(i, "light_hue", tekst_("%.3f", k.h));
      this->zet_(i, "light_saturation", tekst_("%.3f", k.s));
    } else {
      l.warmte.laat(wit(this->bol_.y), this->nu_);
      if (l.kleur) this->zet_(i, "light_mode", "\"temperature\"");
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
                        (this->pagina_ == 0 && this->scherm_ == Scherm::MUZIEK) || this->scherm_ == Scherm::TIMER;
    if (midden && y < 90 && x >= 70 && x < 170) {  // het ronde icoon werkt ook als terug
      this->open(Scherm::START);
      return;
    }
    switch (this->scherm_) {
      case Scherm::LAMPEN:
        if (this->pagina_ == 0 && std::hypot(x - 120, y - 169) <= 60) {
          const bool aan = !this->iets_aan();
          for (int i = 0; i < LAMPEN; i++)
            if (lampen[i].bruikbaar() && lampen[i].brandt() != aan) this->schakel_(i, aan);
        }
        if (this->pagina_ == 3 && y >= RIJ_Y && (y - RIJ_Y) / RIJ_H < LAMPEN) {
          const int i = (y - RIJ_Y) / RIJ_H;
          if (lampen[i].bruikbaar()) this->schakel_(i, !lampen[i].brandt());
        }
        break;
      case Scherm::KLIMAAT:
        if (this->pagina_ == 1 && y >= 115 && y < 225 && this->stand() != Stand::ONBEKEND) {
          if (x >= 85 && x < 155) {  // Eco aan of uit
            const bool eco = *this->eco_.v <= 0.5f;
            this->eco_.laat(eco, this->nu_);
            this->zet_(THERMOSTAAT, "nest_thermostat_eco", eco ? "true" : "false");
            break;
          }
          const bool uit = x >= 155;
          if (!uit && *this->eco_.v > 0.5f) this->zet_(THERMOSTAAT, "nest_thermostat_eco", "false");
          if (!uit) this->eco_.laat(0, this->nu_);
          this->uit_.laat(uit, this->nu_);
          this->zet_(THERMOSTAAT, "nest_thermostat_mode", uit ? "\"off\"" : "\"heat\"");
        }
        break;
      case Scherm::MOODS:
        if (x >= MOOD_X && x < MOOD_X + 3 * MOOD_B && y >= MOOD_Y && y < MOOD_Y + 2 * MOOD_H) {
          this->mood_ = (y - MOOD_Y) / MOOD_H * 3 + (x - MOOD_X) / MOOD_B;
          this->uit_rij_.push_back({Opdracht::MOOD, this->mood_, "", ""});
        } else if (y >= 236 && y < 294) {
          this->open(Scherm::SLAAP);
        }
        break;
      case Scherm::SLAAP:
        if (y >= 188 && y < 245) {
          this->uit_rij_.push_back({Opdracht::FLOW, 0, "", ""});
          this->mood_ = -1;
          this->open(Scherm::START);
        } else if (y >= 248) {
          this->open(Scherm::MOODS);
        }
        break;
      case Scherm::MUZIEK:
        if (!this->speaker() || this->pagina_ != 0 || y < 105 || y > 205) break;
        if (x < 75) this->zet_(MUZIEK, "speaker_prev", "true");
        else if (x > 165) this->zet_(MUZIEK, "speaker_next", "true");
        else {
          this->houd_positie_();
          this->speelt_.laat(!this->speelt(), this->nu_);
          this->zet_(MUZIEK, "speaker_playing", this->speelt() ? "true" : "false");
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
      case Scherm::FLOWS:
        if (y < FLOW_Y || (y - FLOW_Y) / FLOW_H >= N_FLOWS) break;
        this->flow_ = (y - FLOW_Y) / FLOW_H;
        this->flow_op_ = this->nu_;
        this->uit_rij_.push_back({Opdracht::FLOW, this->flow_ + 1, "", ""});  // 0 is Welterusten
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

  Scherm scherm_ = Scherm::START;
  int pagina_ = 0, mood_ = -1, flow_ = -1;
  uint32_t flow_op_ = 0;
  Gebaar gebaar_ = Gebaar::GEEN;
  int x0_ = 0, y0_ = 0, x_ = 0, y_ = 0;
  float sleep_begin_ = 0, sleep_nu_ = 0;
  Bol bol_{-1, 0, 0};
  Waarde doel_, eco_, uit_, speelt_, volume_;
  bool speaker_ = false, timer_loopt_ = false, timer_klaar_ = false;
  int timer_min_ = 15;
  uint32_t timer_eind_ = 0;
  int duur_ = 0;
  float pos_ = 0;              // seconden in het nummer
  uint32_t pos_op_ = 0;        // wanneer dat zo was
  long long pos_bericht_ = -1; // tijdstip van het laatste bericht van Homey
  uint32_t epoch_ = 0;
  bool thermostaat_ = false, doel_wacht_ = false, rook_ = false;
  uint32_t nu_ = 0, doel_op_ = 0, rook_weg_tot_ = 0, melding_tot_ = 0;
  std::vector<Opdracht> uit_rij_;
};

}  // namespace paneel
