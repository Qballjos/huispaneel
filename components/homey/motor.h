#pragma once
// Regels voor de verbinding met Homey, los van ESPHome zodat ze op de computer te testen zijn.
// Motor bepaalt wat er wanneer gevraagd wordt; het echte HTTP-verkeer zit in homey.cpp.
#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "zoeker.h"

namespace esphome::homey {

constexpr size_t N_DEV = dev::AANTAL;
enum class Status : uint8_t { OK, GEEN_VERBINDING, GEWEIGERD };

struct Verzoek {
  const char *methode;
  std::string pad, body;
};
using Ontvanger = std::function<void(const char *, size_t)>;
/// Voert een verzoek uit en geeft de HTTP-status; 0 als er geen antwoord kwam.
using Transport = std::function<int(const Verzoek &, const Ontvanger &)>;

/// Haalt een plaatje van Homey op en pakt het uit. Moet zelf ophouden zodra het tweede argument waar geeft.
using HoesLader = std::function<bool(const std::string &pad, const std::function<bool()> &stop)>;

/// Bericht voor het scherm. waarde is de JSON-waarde zonder aanhalingstekens.
/// cap "available": false als het apparaat niet bereikbaar of niet gevonden is.
/// cap "positie" (MUZIEK): seconden in het nummer en het tijdstip daarvan in milliseconden, met een spatie ertussen.
/// cap "hoes" (MUZIEK): "nieuw" als er een albumhoes klaarligt, "weg" als de vorige niet meer klopt.
/// cap "thermostat_mode.values" (THERMOSTAAT): de standen die hij kent, elk met een komma erachter.
/// cap "mislukt": een opdracht kwam niet aan; dev is dev::AANTAL bij een mood of flow.
/// cap "inhoud" (dev::AANTAL): er is een nieuwe lijst, op te halen met inhoud(). Alles hierna hoort bij die lijst.
struct Melding {
  int dev;  // zie ruimte.h
  std::string cap, waarde;
};

class Motor {
 public:
  explicit Motor(Transport transport, HoesLader lader = nullptr) : transport_(std::move(transport)), lader_(std::move(lader)) {}

  // Vanaf het scherm. json is een complete JSON-waarde, bijvoorbeeld 0.5 of "color" met aanhalingstekens.
  // De nummers horen bij de lijst die het scherm het laatst ophaalde. Een opdracht onthoudt meteen het ID,
  // zodat een nieuwe lijst onderweg nooit het verkeerde apparaat raakt.
  void zet(int d, const std::string &cap, const std::string &json, uint32_t nu) {
    if (!mag_zetten(d, cap)) return;
    std::lock_guard<std::mutex> slot(this->slot_);
    const std::string id = this->getoond_ ? id_van_(*this->getoond_, d) : "";
    if (id.empty()) return;
    auto &q = this->rij_;
    q.erase(std::remove_if(q.begin(), q.end(),
                           [&](const Opdracht &o) { return o.soort == Soort::ZET && o.id == id && o.cap == cap; }),
            q.end());
    q.push_back({Soort::ZET, d, id, cap, json, nu});
  }
  void mood(int i, uint32_t nu) {
    std::lock_guard<std::mutex> slot(this->slot_);
    if (!this->getoond_ || i < 0 || i >= (int) this->getoond_->moods.size()) return;
    this->rij_.push_back({Soort::MOOD, i, this->getoond_->moods[i].id, "", "", nu});
  }
  /// dev::SLAAP is de flow voor Welterusten.
  void flow(int i, uint32_t nu) {
    std::lock_guard<std::mutex> slot(this->slot_);
    if (!this->getoond_ || i < 0 || (i != dev::SLAAP && i >= (int) this->getoond_->flows.size())) return;
    const Ding &f = i == dev::SLAAP ? this->getoond_->slaap : this->getoond_->flows[i];
    if (f) this->rij_.push_back({f.kan & Ding::GEAVANCEERD ? Soort::GROTE_FLOW : Soort::FLOW, i, f.id, "", "", nu});
  }
  /// In welke ruimte het paneel staat: het ID van Homey, of leeg.
  void ruimte(const std::string &id) {
    std::lock_guard<std::mutex> slot(this->slot_);
    if (this->ruimte_ == id) return;
    this->ruimte_ = id;
    this->zoek_ = this->haast_ = true;
  }
  /// Er is een ander adres of een andere sleutel ingevuld.
  void nieuwe_sleutel() {
    std::lock_guard<std::mutex> slot(this->slot_);
    this->zoek_ = this->haast_ = true;
  }
  /// Kijk opnieuw wat er in Homey staat, bijvoorbeeld omdat iemand de lijst opent.
  void zoek() {
    std::lock_guard<std::mutex> slot(this->slot_);
    this->zoek_ = true;
  }
  /// De lijst bij het laatste bericht "inhoud".
  std::shared_ptr<const Inhoud> inhoud() {
    std::lock_guard<std::mutex> slot(this->slot_);
    return this->getoond_ = this->nieuwste_;
  }
  void actief(bool wakker) {
    std::lock_guard<std::mutex> slot(this->slot_);
    this->wakker_ = wakker;
  }
  /// Alleen als Muziek open is kost de albumhoes tijd en geheugen.
  void muziek_open(bool open) {
    std::lock_guard<std::mutex> slot(this->slot_);
    this->muziek_ = open;
  }
  Status status() const {
    std::lock_guard<std::mutex> slot(this->slot_);
    return this->status_;
  }
  std::vector<Melding> ophalen() {
    std::vector<Melding> uit;
    std::lock_guard<std::mutex> slot(this->slot_);
    uit.swap(this->uit_);
    return uit;
  }

  /// Doet hooguit een ding. Onwaar als er nu niets te doen is. Altijd vanuit dezelfde taak aanroepen.
  bool stap(uint32_t nu) {
    this->kijk_ruimte_();
    this->kijk_muziek_(nu);
    if (auto o = this->volgende_opdracht_(nu)) {
      this->voer_uit_(*o, nu);
      return true;
    }
    if (this->wacht_ && (int32_t) (nu - this->wacht_tot_) < 0) return false;
    if (this->moet_zoeken_(nu)) {
      this->zoek_stap_(nu);
      return true;
    }
    if (!this->inhoud_) return false;
    for (size_t i = 0; i < N_DEV; i++) {
      if (!this->id_[i].empty() && this->aan_de_beurt_(i, nu)) {
        this->lees_(i, nu);
        return true;
      }
    }
    return this->laad_hoes_(nu);
  }

  // Live meeluisteren, ook vanuit de netwerktaak. Valt het weg, dan vraagt de motor alles weer zelf op.
  /// Welke apparaten te volgen zijn. Verandert live_lijst(), dan is het een andere lijst.
  std::vector<std::string> live_ids() const {
    std::vector<std::string> uit;
    for (size_t i = 0; i < N_DEV; i++)
      if (!this->id_[i].empty() && i != (size_t) dev::WEER && std::find(uit.begin(), uit.end(), this->id_[i]) == uit.end()) uit.push_back(this->id_[i]);
    return uit;
  }
  uint32_t live_lijst() const { return this->lijst_nr_; }
  /// Een bericht van Homey. Zonder cap: vanaf nu komen wijzigingen van dit apparaat vanzelf binnen.
  void live(const std::string &id, const std::string &cap, const std::string &waarde, uint32_t nu) {
    std::vector<Melding> nieuw;
    for (size_t i = 0; i < N_DEV; i++) {
      if (this->id_[i] != id || i == (size_t) dev::WEER) continue;
      if (cap.empty()) {
        this->live_[i] = true;
        this->gelezen_[i] = false;  // nog een keer lezen: tussen de vorige keer en nu kan er iets veranderd zijn
      } else if (i == (size_t) dev::MUZIEK && (cap == "speaker_track" || cap == "speaker_album" || cap == "speaker_playing")) {
        this->vroeg_[i] = true;  // de hoes en de plek in het nummer horen erbij, dus alles samen ophalen
        this->vroeg_op_[i] = nu + 500;
      }
      if (!cap.empty()) nieuw.push_back({(int) i, cap, waarde});
    }
    if (!nieuw.empty()) this->meld_(nieuw);
  }
  void live_weg() { this->live_.fill(false); }

  static bool mag_zetten(int d, const std::string &cap) {
    auto in = [&](std::initializer_list<const char *> l) {
      return std::any_of(l.begin(), l.end(), [&](const char *c) { return cap == c; });
    };
    if (d >= dev::LAMP && d < dev::LAMP + dev::N_LAMPEN)
      return in({"onoff", "dim", "light_hue", "light_saturation", "light_temperature", "light_mode"});
    if (d >= dev::ZON && d < dev::ZON + dev::N_ZON) return in({"windowcoverings_set", "windowcoverings_state", "windowcoverings_closed"});
    if (d == dev::MUZIEK) return in({"speaker_playing", "speaker_prev", "speaker_next", "volume_set"});
    return d == dev::THERMOSTAAT && in({"target_temperature", "thermostat_mode", "nest_thermostat_mode", "nest_thermostat_eco"});
  }

 protected:
  static constexpr uint32_t OPDRACHT_MAX_MS = 10000;  // ouder: weggooien, anders gaat na een storing ineens een lamp aan
  static constexpr uint32_t TERUGLEZEN_MS = 3200;     // net na de rust in paneel::Waarde

  static constexpr uint32_t ZON_MS = 60000;           // zo lang kan een rolgordijn onderweg zijn
  static constexpr uint32_t LIVE_MS = 300000;
  static constexpr uint32_t ZOEK_RUST_MS = 15000;     // niet bij elke tik de hele lijst ophalen
  static constexpr uint32_t ZOEK_WEER_MS = 6 * 3600000u;

  static constexpr const char *STANDEN[] = {"thermostat_mode", "nest_thermostat_mode"};

  enum class Soort : uint8_t { ZET, MOOD, FLOW, GROTE_FLOW };
  struct Opdracht {
    Soort soort;
    int nr;
    std::string id, cap, json;
    uint32_t op;
  };

  static bool is_zon_(int d) { return d >= dev::ZON && d < dev::ZON + dev::N_ZON; }
  static std::string id_van_(const Inhoud &i, int d) {
    auto uit = [](const std::vector<Ding> &l, int n) { return n >= 0 && n < (int) l.size() ? l[n].id : std::string(); };
    if (d == dev::THERMOSTAAT) return i.thermostaat.id;
    if (d == dev::THERMOMETER) return i.thermostaat ? "" : i.thermometer.id;  // alleen als vervanger
    if (d == dev::MUZIEK) return i.speaker.id;
    if (d == dev::WEER) return "weer";
    if (d >= dev::CONTACT) return uit(i.contacten, d - dev::CONTACT);
    if (d >= dev::ROOK) return uit(i.rook, d - dev::ROOK);
    if (d >= dev::ZON) return uit(i.zonwering, d - dev::ZON);
    return uit(i.lampen, d - dev::LAMP);
  }

  std::optional<Opdracht> volgende_opdracht_(uint32_t nu) {
    std::lock_guard<std::mutex> slot(this->slot_);
    auto &q = this->rij_;
    q.erase(std::remove_if(q.begin(), q.end(),
                           [&](const Opdracht &o) { return (int32_t) (nu - o.op) > (int32_t) OPDRACHT_MAX_MS; }),
            q.end());
    if (q.empty() || this->status_ == Status::GEWEIGERD) return std::nullopt;
    Opdracht o = q.front();
    q.erase(q.begin());
    return o;
  }

  void voer_uit_(const Opdracht &o, uint32_t nu) {
    static const char *const BASIS[] = {"", "/api/manager/moods/mood/", "/api/manager/flow/flow/", "/api/manager/flow/advancedflow/"};
    const Verzoek v = o.soort == Soort::ZET
                          ? Verzoek{"PUT", APPARATEN + o.id + "/capability/" + o.cap, "{\"value\":" + o.json + "}"}
                          : Verzoek{"POST", BASIS[(int) o.soort] + o.id + (o.soort == Soort::MOOD ? "/set" : "/trigger"), "{}"};
    if (!this->vraag_(v, [](const char *, size_t) {}, nu, nullptr))
      this->meld_({{o.soort == Soort::ZET ? o.nr : dev::AANTAL, "mislukt", "true"}});
    if (o.soort == Soort::ZET && is_zon_(o.nr)) {
      this->zon_beweegt_ = true;
      this->zon_tot_ = nu + ZON_MS;
    }
    // Teruglezen, ook als het mislukte: het scherm moet de echte stand tonen.
    for (size_t i = 0; i < N_DEV; i++) {
      if (o.soort == Soort::ZET ? (int) i != o.nr : (int) i > dev::THERMOSTAAT) continue;
      this->vroeg_[i] = true;
      this->vroeg_op_[i] = nu + TERUGLEZEN_MS;
    }
  }

  bool aan_de_beurt_(size_t i, uint32_t nu) {
    if (!this->gelezen_[i] || (this->vroeg_[i] && (int32_t) (nu - this->vroeg_op_[i]) >= 0)) return true;
    bool wakker;
    {
      std::lock_guard<std::mutex> slot(this->slot_);
      wakker = this->wakker_;
    }
    const bool melder = (int) i >= dev::ROOK;
    if (!melder && !wakker) return false;
    // Wat vanzelf binnenkomt controleren we alleen af en toe. Rookmelders vaker: daar mag niets tussendoor glippen.
    if (this->live_[i] && i != (size_t) dev::MUZIEK)
      return nu - this->laatst_[i] >= (melder && (int) i < dev::CONTACT ? 30000u : LIVE_MS);
    if (this->zon_beweegt_ && is_zon_((int) i)) {
      if ((int32_t) (nu - this->zon_tot_) < 0) return nu - this->laatst_[i] >= 5000;
      this->zon_beweegt_ = false;
    }
    if (i == (size_t) dev::WEER) return nu - this->laatst_[i] >= 900000;
    if (i == (size_t) dev::MUZIEK && this->open_) return nu - this->laatst_[i] >= 5000;
    return nu - this->laatst_[i] >= ((melder && wakker) || i == (size_t) dev::MUZIEK ? 10000u : 30000u);
  }

  void lees_(size_t i, uint32_t nu) {
    std::vector<Melding> nieuw;
    std::string nummer, album, plaatje, positie, tijdstip;
    std::array<std::string, 2> standen;
    const int d = (int) i;
    Lezer lezer([&](const Pad &p, const std::string &w) {
      if (d == dev::WEER) {
        if (p[1].empty() && (p[0] == "temperature" || p[0] == "state" || p[0] == "iconId")) nieuw.push_back({d, p[0], w});
        if (p[0] == "forecastHourly" && !p[2].empty() && p[3].empty()) nieuw.push_back({d, "uur" + p[1] + "." + p[2], w});
        if (p[0] == "forecast" && !p[2].empty() && p[3].empty()) nieuw.push_back({d, "dag" + p[1] + "." + p[2], w});
        return;
      }
      if (p[0] == "available" && p[1].empty()) nieuw.push_back({d, "available", w});
      if (p[0] == "capabilitiesObj" && p[2] == "value" && p[3].empty()) nieuw.push_back({d, p[1], w});
      if (d == dev::THERMOSTAAT && p[0] == "capabilitiesObj") {  // wat deze thermostaat aankan
        if (p[1] == "target_temperature" && (p[2] == "min" || p[2] == "max" || p[2] == "step") && p[3].empty())
          nieuw.push_back({d, p[1] + "." + p[2], w});
        if (p[2] == "values" && p[4] == "id")
          for (size_t k = 0; k < standen.size(); k++) if (p[1] == STANDEN[k]) standen[k] += w + ",";
      }
      if (d != dev::MUZIEK) return;
      if (p[0] == "images" && p[1] == "0" && p[2] == "imageObj" && p[3] == "url") plaatje = w;
      if (p[1] == "speaker_track" && p[2] == "value") nummer = w;
      if (p[1] == "speaker_album" && p[2] == "value") album = w;
      if (p[1] == "speaker_position" && p[2] == "value") positie = w;
      if (p[1] == "speaker_position" && p[2] == "lastUpdated") tijdstip = w;
    }, d == dev::WEER || d == dev::MUZIEK || d == dev::THERMOSTAAT);
    int code = 0;
    const bool bijzaak = d == dev::WEER || d == dev::MUZIEK;
    if (this->vraag_({"GET", d == dev::WEER ? "/api/manager/weather/weather" : APPARATEN + this->id_[i], ""}, [&](const char *s, size_t n) { lezer.voer(s, n); }, nu, &code,
                     [&] { return lezer.klaar(); }, bijzaak)) {
      if (d == dev::WEER) nieuw.push_back({d, "available", "true"});
      for (size_t k = 0; k < standen.size(); k++)
        if (!standen[k].empty()) nieuw.push_back({d, std::string(STANDEN[k]) + ".values", standen[k]});
      if (d == dev::MUZIEK) {
        if (!positie.empty() && !tijdstip.empty()) nieuw.push_back({d, "positie", positie + " " + tijdstip});
        const std::string sleutel = nummer + "\n" + album + "\n" + plaatje;
        if (sleutel != this->hoes_van_) {
          this->hoes_van_ = sleutel;
          this->hoes_pad_ = plaatje.compare(0, PLAATJES.size(), PLAATJES) == 0 && goed_id(plaatje.substr(PLAATJES.size())) ? plaatje : "";
          this->hoes_opnieuw_(nu);
          nieuw.push_back({d, "hoes", "weg"});
        }
      }
      this->meld_(nieuw);
    } else if (bijzaak && code > 0) {  // geen reden om heel Homey weg te melden
      this->meld_({{d, "available", "false"}});
      if (code == 404 && d == dev::MUZIEK) this->opnieuw_ = true;
    } else if (code == 404) {  // opnieuw gekoppeld in Homey: dan heeft het een ander ID
      this->opnieuw_ = true;
      this->meld_({{d, "available", "false"}});
    } else {
      return;
    }
    this->gelezen_[i] = true;
    // Alleen als de rust voorbij is: eerder gelezen waarden negeert het scherm nog.
    if ((int32_t) (nu - this->vroeg_op_[i]) >= 0) this->vroeg_[i] = false;
    this->laatst_[i] = nu;
  }

  void hoes_opnieuw_(uint32_t nu) {
    this->hoes_klaar_ = false;
    this->hoes_pogingen_ = 0;
    this->hoes_op_ = nu + 500;  // het scherm geeft eerst het geheugen van de vorige terug
  }
  void kijk_muziek_(uint32_t nu) {
    {
      std::lock_guard<std::mutex> slot(this->slot_);
      if (this->open_ == this->muziek_) return;
      this->open_ = this->muziek_;
    }
    this->hoes_opnieuw_(nu);
    if (this->open_) this->gelezen_[(size_t) dev::MUZIEK] = false;  // meteen verse gegevens
    else this->meld_({{dev::MUZIEK, "hoes", "weg"}});
  }
  bool laad_hoes_(uint32_t nu) {
    if (!this->lader_ || !this->open_ || this->hoes_klaar_ || this->hoes_pad_.empty() || this->hoes_pogingen_ >= 3 ||
        (int32_t) (nu - this->hoes_op_) < 0)
      return false;
    auto stop = [this] {  // een tik op het scherm wacht niet op een plaatje
      std::lock_guard<std::mutex> slot(this->slot_);
      return !this->rij_.empty() || !this->muziek_;
    };
    this->hoes_klaar_ = this->lader_(this->hoes_pad_, stop);
    if (this->hoes_klaar_) {
      this->meld_({{dev::MUZIEK, "hoes", "nieuw"}});
    } else {
      if (!stop()) this->hoes_pogingen_++;
      this->hoes_op_ = nu + 1000;
    }
    return true;
  }

  void kijk_ruimte_() {
    std::lock_guard<std::mutex> slot(this->slot_);
    if (!this->haast_) return;
    this->haast_ = this->rust_ = this->wacht_ = false;
    this->meteen_ = true;
    this->zoeker_.reset();  // andere ruimte of sleutel: wat we al hadden telt niet meer
  }
  /// Zoeken gebeurt in stappen van een verzoek, zodat een tik op het scherm er steeds tussendoor kan.
  bool moet_zoeken_(uint32_t nu) {
    std::lock_guard<std::mutex> slot(this->slot_);
    if (this->rust_ && (int32_t) (nu - this->rust_tot_) < 0) return false;
    this->rust_ = false;
    if (this->zoeker_) return true;
    const uint32_t oud = nu - this->gezocht_op_;
    const bool nodig = !this->inhoud_ || this->meteen_ || (this->zoek_ && oud >= ZOEK_RUST_MS) ||
                       (this->opnieuw_ && oud >= 60000) || (!this->inhoud_->recht && oud >= 600000) || oud >= ZOEK_WEER_MS;
    if (!nodig) return false;
    this->zoek_ = this->opnieuw_ = this->meteen_ = false;
    this->zoeker_ = std::make_unique<Zoeker>(this->ruimte_);
    return true;
  }
  void zoek_stap_(uint32_t nu) {
    Zoeker &z = *this->zoeker_;
    Lezer &lezer = z.begin();
    int code = 0;
    // Zonder de lijst met apparaten gaat het niet; de rest mag ontbreken als de sleutel dat recht niet heeft.
    const bool bijzaak = z.fase() != Zoeker::APPARATEN;
    const bool goed = this->vraag_({"GET", std::string("/api/manager/") + z.pad(), ""}, [&](const char *s, size_t n) { lezer.voer(s, n); }, nu,
                                   &code, [&] { return lezer.klaar(); }, bijzaak);
    if (!goed && !(bijzaak && (code == 403 || code == 404))) {  // straks dezelfde stap nog eens
      if (bijzaak && code > 0 && code != 401) {
        this->rust_ = true;
        this->rust_tot_ = nu + 5000;
      }
      return;
    }
    z.klaar(goed);
    if (z.fase() != Zoeker::KLAAR) return;
    this->wissel_(std::move(z.inhoud()), nu);
    this->zoeker_.reset();
  }
  void wissel_(Inhoud nieuw, uint32_t nu) {
    this->gezocht_op_ = nu;
    if (this->inhoud_ && *this->inhoud_ == nieuw) return;
    this->inhoud_ = std::make_shared<const Inhoud>(std::move(nieuw));
    for (size_t i = 0; i < N_DEV; i++) this->id_[i] = id_van_(*this->inhoud_, (int) i);
    this->gelezen_.fill(false);
    this->vroeg_.fill(false);
    this->live_.fill(false);
    this->lijst_nr_++;
    this->hoes_van_ = "?";  // de volgende keer lezen we ook de albumhoes opnieuw
    std::lock_guard<std::mutex> slot(this->slot_);
    this->uit_.clear();  // hoorde nog bij de vorige lijst
    this->nieuwste_ = this->inhoud_;
    this->uit_.push_back({dev::AANTAL, "inhoud", ""});
  }

  /// Doet het verzoek en houdt bij of Homey bereikbaar is. 404 is een antwoord, dus geen storing.
  bool vraag_(const Verzoek &v, const Ontvanger &uit, uint32_t nu, int *code,
              const std::function<bool()> &compleet = [] { return true; }, bool bijzaak = false) {
    const int c = this->transport_(v, uit);
    if (code) *code = c;
    const bool goed = c >= 200 && c < 300 && compleet();
    std::lock_guard<std::mutex> slot(this->slot_);
    if (goed || c == 404 || (bijzaak && c > 0 && c != 401)) {
      this->fouten_ = 0;
      this->wacht_ = false;
      this->status_ = Status::OK;
      return goed;
    }
    if (c == 401 || c == 403) {
      this->status_ = Status::GEWEIGERD;
      this->wacht_ = true;
      this->wacht_tot_ = nu + 60000;
      return false;
    }
    if (++this->fouten_ < 3) return false;
    this->status_ = Status::GEEN_VERBINDING;
    this->wacht_ = true;
    this->wacht_tot_ = nu + std::min<uint32_t>(60000, 5000u << std::min(this->fouten_ - 3, 4));
    return false;
  }

  void meld_(const std::vector<Melding> &ms) {
    std::lock_guard<std::mutex> slot(this->slot_);
    this->uit_.insert(this->uit_.end(), ms.begin(), ms.end());
  }

  const std::string APPARATEN = "/api/manager/devices/device/", PLAATJES = "/api/image/";

  Transport transport_;
  HoesLader lader_;

  // Gedeeld tussen het scherm en de netwerktaak, bewaakt door slot_
  mutable std::mutex slot_;
  std::vector<Opdracht> rij_;
  std::vector<Melding> uit_;
  Status status_ = Status::GEEN_VERBINDING;
  bool wakker_ = true, muziek_ = false, zoek_ = false, haast_ = false;
  std::string ruimte_;
  std::shared_ptr<const Inhoud> nieuwste_, getoond_;  // de laatste lijst, en die waar het scherm mee werkt

  // Alleen van de netwerktaak
  std::array<std::string, N_DEV> id_;
  std::unique_ptr<Zoeker> zoeker_;
  std::shared_ptr<const Inhoud> inhoud_;
  std::array<uint32_t, N_DEV> laatst_{}, vroeg_op_{};
  std::array<bool, N_DEV> gelezen_{}, vroeg_{}, live_{};
  uint32_t lijst_nr_ = 0;
  bool zon_beweegt_ = false;
  uint32_t zon_tot_ = 0;
  bool opnieuw_ = false, meteen_ = false, rust_ = false, wacht_ = false;
  uint32_t gezocht_op_ = 0, rust_tot_ = 0, wacht_tot_ = 0;
  std::string hoes_van_, hoes_pad_;  // bij welk nummer de hoes hoort en waar hij staat
  bool open_ = false, hoes_klaar_ = false;
  uint32_t hoes_op_ = 0;
  int fouten_ = 0, hoes_pogingen_ = 0;
};

}  // namespace esphome::homey
