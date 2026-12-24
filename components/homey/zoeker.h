#pragma once
// Zoekt in Homey op wat er bij een ruimte hoort: op soort apparaat en plaats, nooit op vaste namen.
// Elke fase is een verzoek. De antwoorden zijn groot, dus alleen wat nodig is blijft bewaard.
#include <memory>
#include "lezer.h"
#include "ruimte.h"

namespace esphome::homey {

inline bool goed_id(const std::string &s) {
  return !s.empty() && s.size() <= 64 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::string::npos;
}

class Zoeker {
 public:
  enum Fase : uint8_t { ZONES, APPARATEN, MOODS, MAPPEN, FLOWS, GEAVANCEERD, KLAAR };

  explicit Zoeker(std::string ruimte) : gekozen_(std::move(ruimte)) {}

  Fase fase() const { return this->fase_; }
  const char *pad() const {
    static const char *const PADEN[] = {"zones/zone/", "devices/device/", "moods/mood/", "flow/flowfolder/", "flow/flow/", "flow/advancedflow/"};
    return PADEN[this->fase_];
  }
  /// Begint opnieuw aan de huidige fase en geeft de lezer waar het antwoord in moet.
  Lezer &begin() {
    this->id_.clear();
    this->een_ = {};
    this->begin_fase_();
    this->lezer_ = std::make_unique<Lezer>([this](const Pad &p, const std::string &w) { this->waarde_(p, w); }, this->fase_ == FLOWS);
    return *this->lezer_;
  }
  /// Het antwoord is compleet, of Homey geeft dit onderdeel niet (gelukt is dan onwaar).
  void klaar(bool gelukt) {
    if (gelukt) this->sluit_();
    else this->begin_fase_();
    if (this->fase_ == ZONES) this->na_zones_(gelukt);
    if (this->fase_ == MOODS) this->na_moods_();
    if (this->fase_ == MAPPEN) this->na_mappen_();
    if (this->fase_ == GEAVANCEERD) this->na_flows_();
    this->fase_ = this->fase_ == APPARATEN && this->uit_.id.empty() ? KLAAR : (Fase) (this->fase_ + 1);
    if (this->fase_ == KLAAR) this->orden_();
  }
  Inhoud &inhoud() { return this->uit_; }

 protected:
  struct Tak { std::string id, naam, ouder; };
  enum : uint8_t { HIER = 1, KNOP = 2 };
  // Het ding dat nu langskomt in de lijst van Homey
  struct Een {
    std::string naam, zone, soort, eigen_soort, ouder;
    uint8_t kan = 0, zon = 0;
    bool onoff = false, doel = false, graden = false, speelt = false, contact = false, rook = false;
    bool mag = true, hier = false, start = false, los = false;
  };
  struct Los { uint32_t id; uint8_t wat; };

  void begin_fase_() {
    switch (this->fase_) {
      case ZONES: case MAPPEN: this->takken_.clear(); break;
      case APPARATEN:
        this->bekend_.clear();
        this->uit_.lampen.clear(); this->uit_.zonwering.clear(); this->uit_.contacten.clear(); this->uit_.rook.clear();
        this->uit_.thermostaat = this->uit_.thermometer = this->uit_.speaker = {};
        break;
      case MOODS: this->moods_.clear(); break;
      case FLOWS: this->uit_.flows.clear(); this->uit_.slaap = {}; break;
      case GEAVANCEERD: {  // alleen de geavanceerde weer weg: de gewone zijn al binnen
        auto &f = this->uit_.flows;
        f.erase(std::remove_if(f.begin(), f.end(), [](const Ding &d) { return d.kan & Ding::GEAVANCEERD; }), f.end());
        if (this->uit_.slaap.kan & Ding::GEAVANCEERD) this->uit_.slaap = {};
        break;
      }
      default: break;
    }
  }

  void waarde_(const Pad &p, const std::string &w) {
    if (!goed_id(p[0]) || p[1].empty()) return;
    if (p[0] != this->id_) {
      this->sluit_();
      this->id_ = p[0];
    }
    Een &e = this->een_;
    const std::string v = w == "null" ? "" : w;
    if (p[2].empty()) {
      if (p[1] == "name") e.naam = kaal(v);
      if (p[1] == "zone") e.zone = v;
      if (p[1] == "class") e.soort = v;
      if (p[1] == "virtualClass") e.eigen_soort = v;
      if (p[1] == "parent") e.ouder = v;
      if (p[1] == "folder") e.hier |= this->is_map_(v);
      if ((p[1] == "enabled" && w == "false") || (p[1] == "broken" && w == "true")) e.mag = false;
      return;
    }
    if (this->fase_ == APPARATEN && p[1] == "capabilitiesObj") {
      const std::string &c = p[2];
      if (c == "onoff") e.onoff = true;
      if (c == "dim") e.kan |= Ding::DIM;
      if (c == "light_hue") e.kan |= Ding::KLEUR;
      if (c == "light_temperature") e.kan |= Ding::WIT;
      if (c == "light_mode") e.kan |= Ding::MODUS;
      if (c == "windowcoverings_set") e.zon |= Ding::POSITIE;
      if (c == "windowcoverings_state") e.zon |= Ding::RICHTING;
      if (c == "windowcoverings_closed") e.zon |= Ding::SLUIT;
      if (c == "nest_thermostat_eco") e.kan |= Ding::NEST;
      if (c == "thermostat_mode") e.kan |= Ding::STAND;
      if (c == "target_temperature") e.doel = true;
      if (c == "measure_temperature") e.graden = true;
      if (c == "speaker_playing") e.speelt = true;
      if (c == "alarm_contact") e.contact = true;
      if (c == "alarm_smoke") e.rook = true;
    }
    if (this->fase_ == FLOWS) {
      if (p[1] == "trigger" && p[2] == "id") this->kaart_(w, true);
      if (p[1] == "trigger" && p[2] == "args" && p[3] == "action" && p[4].empty()) e.los |= is_los_(w);
      if ((p[1] == "conditions" || p[1] == "actions") && p[3] == "id") this->kaart_(w, false);
    }
    if (this->fase_ == GEAVANCEERD && p[1] == "cards") {
      // Van een kaart komen soort en ID los van elkaar binnen, in elke volgorde.
      if (p[2] != this->kaart_nr_) {
        this->kaart_klaar_();
        this->kaart_nr_ = p[2];
      }
      if (p[3] == "id") this->kaart_id_ = w;
      if (p[3] == "type") this->kaart_soort_ = w;
    }
  }

  void kaart_klaar_() {
    if (this->kaart_soort_ == "start") this->een_.start = true;
    if (!this->kaart_id_.empty()) this->kaart_(this->kaart_id_, this->kaart_soort_ == "trigger");
    this->kaart_nr_.clear();
    this->kaart_id_.clear();
    this->kaart_soort_.clear();
  }
  /// Een kaart van een flow: gaat hij over een apparaat hier, en start iemand hem met de hand?
  void kaart_(const std::string &id, bool begin) {
    if (begin && id.find("programmatic_trigger") != std::string::npos) this->een_.start = true;
    static const std::string VOOR = "homey:device:";
    if (id.compare(0, VOOR.size(), VOOR) != 0) return;
    const size_t eind = id.find(':', VOOR.size());
    const uint32_t k = kenmerk(id.substr(VOOR.size(), eind == std::string::npos ? eind : eind - VOOR.size()));
    for (auto &l : this->bekend_) {
      if (l.id != k) continue;
      if (l.wat & HIER) this->een_.hier = true;
      if (begin && (l.wat & KNOP) && !is_meting_(id)) {
        this->een_.start = true;
        if (eind != std::string::npos) this->een_.los |= is_los_(id.substr(eind));
      }
      return;
    }
  }
  /// Vasthouden en loslaten hoort bij een echte knop, niet bij een tik op het paneel.
  static bool is_los_(const std::string &s) {
    const std::string n = netjes(s);
    for (const char *w : {"hold", "release", "long"}) if (n.find(w) != std::string::npos) return true;
    return false;
  }
  /// Een lege batterij van een afstandsbediening is geen druk op de knop.
  static bool is_meting_(const std::string &s) {
    for (const char *w : {"battery", ":measure_", ":alarm_"}) if (s.find(w) != std::string::npos) return true;
    return false;
  }
  static bool is_slaap_(const std::string &naam) {
    const std::string n = netjes(naam);
    for (const char *w : {"welterusten", "slaap lekker", "good night", "goodnight", "gute nacht", "bonne nuit", "buenas noches", "buonanotte",
                          "boa noite", "god natt", "godnat"})
      if (n.find(w) != std::string::npos) return true;
    return false;
  }

  void sluit_() {  // het vorige ding is helemaal langs geweest
    if (this->fase_ == GEAVANCEERD) this->kaart_klaar_();
    Een e = std::move(this->een_);
    this->een_ = {};
    const std::string id = std::move(this->id_);
    this->id_.clear();
    if (id.empty() || e.naam.empty()) return;
    if (this->fase_ == ZONES || this->fase_ == MAPPEN) this->takken_.push_back({id, e.naam, e.ouder});
    if (this->fase_ == APPARATEN) this->apparaat_(id, e);
    if (this->fase_ == MOODS) {
      for (size_t i = 0; i < this->omhoog_.size(); i++)
        if (this->omhoog_[i] == e.zone) this->moods_.push_back({i + 1, {id, moodnaam(e.naam)}});
      if (this->is_hier_(e.zone)) this->moods_.push_back({0, {id, moodnaam(e.naam)}});
    }
    if (this->fase_ == FLOWS || this->fase_ == GEAVANCEERD) {
      if (!e.mag || !e.start) return;
      const uint8_t kan = this->fase_ == GEAVANCEERD ? Ding::GEAVANCEERD : 0;
      const Ding d{id, flownaam(e.naam), kan, !e.los};
      if (is_slaap_(e.naam) && (!this->uit_.slaap || (e.hier && !this->slaap_hier_))) {
        this->uit_.slaap = d;
        this->slaap_hier_ = e.hier;
      }
      if (e.hier) this->uit_.flows.push_back(d);
    }
  }

  void apparaat_(const std::string &id, const Een &e) {
    const std::string &soort = e.eigen_soort.empty() ? e.soort : e.eigen_soort;  // "dit stopcontact is een lamp"
    const bool hier = this->is_hier_(e.zone);
    const uint8_t wat = (hier ? HIER : 0) | (soort == "remote" || soort == "button" ? KNOP : 0);
    if (wat) this->bekend_.push_back({kenmerk(id), wat});
    if (e.contact && soort == "sensor") this->uit_.contacten.push_back({id, deurnaam(e.naam)});  // dus geen vaatwasser
    if (e.rook) this->uit_.rook.push_back({id, e.naam});
    if (!hier) return;
    if (soort == "light" && e.onoff) this->uit_.lampen.push_back({id, e.naam, (uint8_t) (e.kan & (Ding::DIM | Ding::KLEUR | Ding::WIT | Ding::MODUS))});
    // Een zonnescherm uitdraaien zonder naar buiten te kijken is niet altijd slim: pas na een vinkje. Garagedeuren nooit.
    if (e.zon && soort != "garagedoor") this->uit_.zonwering.push_back({id, e.naam, e.zon, soort != "sunshade"});
    if (e.doel && (!this->uit_.thermostaat || (soort == "thermostat" && !this->echte_thermostaat_))) {
      this->uit_.thermostaat = {id, e.naam, (uint8_t) (e.kan & (Ding::NEST | Ding::STAND))};
      this->echte_thermostaat_ = soort == "thermostat";
    }
    if (e.graden && soort == "sensor" && !this->uit_.thermometer) this->uit_.thermometer = {id, e.naam};
    if (e.speelt && soort == "speaker" && (!this->uit_.speaker || netjes(e.naam) == netjes(this->uit_.naam)))
      this->uit_.speaker = {id, e.naam};
  }

  bool is_hier_(const std::string &zone) const { return std::find(this->hier_.begin(), this->hier_.end(), zone) != this->hier_.end(); }
  bool is_map_(const std::string &map) const { return std::find(this->mappen_.begin(), this->mappen_.end(), map) != this->mappen_.end(); }

  /// Voegt alles toe wat onder de gevonden takken hangt.
  void met_kinderen_(std::vector<std::string> &lijst) const {
    for (size_t i = 0; i < lijst.size(); i++)
      for (auto &t : this->takken_)
        if (t.ouder == lijst[i] && std::find(lijst.begin(), lijst.end(), t.id) == lijst.end()) lijst.push_back(t.id);
  }
  void na_zones_(bool gelukt) {
    this->uit_.recht = gelukt;
    auto &t = this->takken_;
    std::sort(t.begin(), t.end(), [](const Tak &a, const Tak &b) { return netjes(a.naam) < netjes(b.naam); });
    std::vector<bool> gehad(t.size());
    std::function<void(size_t, int)> zet = [&](size_t i, int diep) {
      if (gehad[i] || this->uit_.ruimtes.size() >= (size_t) dev::N_RUIMTES || diep > 8) return;
      gehad[i] = true;
      this->uit_.ruimtes.push_back({t[i].id, t[i].naam, diep});
      for (size_t k = 0; k < t.size(); k++) if (t[k].ouder == t[i].id) zet(k, diep + 1);
    };
    auto heeft_ouder = [&](const Tak &x) { return std::any_of(t.begin(), t.end(), [&](const Tak &y) { return y.id == x.ouder; }); };
    for (size_t i = 0; i < t.size(); i++) if (!heeft_ouder(t[i])) zet(i, 0);
    for (size_t i = 0; i < t.size(); i++) zet(i, 0);  // een kring zonder begin komt er ook in
    for (auto &x : t) if (x.id == this->gekozen_) { this->uit_.id = x.id; this->uit_.naam = x.naam; }
    if (this->uit_.id.empty()) return;
    this->hier_ = {this->uit_.id};
    this->met_kinderen_(this->hier_);
    for (auto &x : t) if (this->is_hier_(x.id)) this->namen_.push_back(netjes(x.naam));
    for (std::string nu = this->uit_.id; this->omhoog_.size() < 8;) {
      auto x = std::find_if(t.begin(), t.end(), [&](const Tak &y) { return y.id == nu; });
      if (x == t.end() || x->ouder.empty()) break;
      nu = x->ouder;
      this->omhoog_.push_back(nu);
    }
  }
  void na_moods_() {  // die van de ruimte zelf, en anders die van het dichtstbijzijnde gebied erboven
    size_t beste = 99;
    for (auto &m : this->moods_) beste = std::min(beste, m.first);
    this->uit_.moods.clear();
    for (auto &m : this->moods_) if (m.first == beste) this->uit_.moods.push_back(m.second);
  }
  void na_mappen_() {
    this->mappen_.clear();
    for (auto &t : this->takken_)
      if (std::find(this->namen_.begin(), this->namen_.end(), netjes(t.naam)) != this->namen_.end()) this->mappen_.push_back(t.id);
    this->met_kinderen_(this->mappen_);
  }
  void na_flows_() {  // Welterusten heeft zijn eigen knop
    auto &f = this->uit_.flows;
    f.erase(std::remove_if(f.begin(), f.end(), [this](const Ding &d) { return d.id == this->uit_.slaap.id; }), f.end());
  }
  void orden_() {
    auto te_veel = [](const std::vector<Ding> &l, int max) { return std::max(0, (int) l.size() - max); };
    this->uit_.meer_contacten = te_veel(this->uit_.contacten, dev::N_CONTACTEN);
    this->uit_.meer_rook = te_veel(this->uit_.rook, dev::N_ROOK);
    auto maak = [](std::vector<Ding> &l, size_t max) {
      std::stable_sort(l.begin(), l.end(), [](const Ding &a, const Ding &b) {
        return a.standaard != b.standaard ? a.standaard : netjes(a.naam) < netjes(b.naam);
      });
      if (l.size() > max) l.resize(max);
      l.shrink_to_fit();
    };
    maak(this->uit_.lampen, dev::N_LAMPEN);
    maak(this->uit_.zonwering, dev::N_ZON);
    maak(this->uit_.flows, dev::N_FLOWS);
    maak(this->uit_.moods, dev::N_MOODS);
    maak(this->uit_.contacten, dev::N_CONTACTEN);
    maak(this->uit_.rook, dev::N_ROOK);
  }

  std::string gekozen_;
  Fase fase_ = ZONES;
  Inhoud uit_;
  std::unique_ptr<Lezer> lezer_;
  std::string id_, kaart_nr_, kaart_id_, kaart_soort_;
  Een een_;
  std::vector<Tak> takken_;
  std::vector<std::string> hier_, omhoog_, namen_, mappen_;  // zones hier, gebieden erboven, namen van hier, mappen met flows
  std::vector<Los> bekend_;
  std::vector<std::pair<size_t, Ding>> moods_;
  bool slaap_hier_ = false, echte_thermostaat_ = false;
};

}  // namespace esphome::homey
