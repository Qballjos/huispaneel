#pragma once
// Regels voor de verbinding met Homey, los van ESPHome zodat ze op de computer te testen zijn.
// Motor bepaalt wat er wanneer gevraagd wordt; het echte HTTP-verkeer zit in homey.cpp.
#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace esphome::homey {

// Alleen deze apparaten kan het paneel lezen. Bedienen kan alleen tot en met THERMOSTAAT, en MUZIEK.
enum class Dev : uint8_t {
  HANGLAMP, MIDDEN, LINKS, TVLAMP, TVSTRIP, SCHILDERIJ, THERMOSTAAT,
  ROOK, VOORDEUR, KEUKENDEUR, ZOLDERDEUR,
  MUZIEK, WEER, AANTAL  // WEER is geen apparaat, maar wordt net zo gelezen
};
constexpr size_t N_DEV = (size_t) Dev::AANTAL;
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

/// Namen zoals ze in Homey staan. Hoofdletters en spaties eromheen maken niet uit.
/// Met "speaker:" ervoor telt alleen een apparaat van die soort, voor als een naam vaker voorkomt.
/// Flows zijn geavanceerde flows; met "gewoon:" ervoor is het een gewone.
struct Namen {
  std::array<std::string, N_DEV> apparaat;
  std::vector<std::string> moods, flows;
};

/// Bericht voor het scherm. waarde is de JSON-waarde zonder aanhalingstekens.
/// cap "available": false als het apparaat niet bereikbaar of niet gevonden is.
/// cap "positie" (MUZIEK): seconden in het nummer en het tijdstip daarvan in milliseconden, met een spatie ertussen.
/// cap "hoes" (MUZIEK): "nieuw" als er een albumhoes klaarligt, "weg" als de vorige niet meer klopt.
/// cap "mislukt": een opdracht kwam niet aan; dev is AANTAL bij een mood of flow.
struct Melding {
  Dev dev;
  std::string cap, waarde;
};

using Pad = std::array<std::string, 4>;  // sleutels van buiten naar binnen; ongebruikt is leeg

/// Leest JSON in stukjes en meldt losse waarden tot vier niveaus diep. Lijsten slaat hij over,
/// tenzij je erom vraagt; dan is het volgnummer de sleutel.
/// Zo past een antwoord van honderden kB in een bord met weinig geheugen.
class Lezer {
 public:
  using Terug = std::function<void(const Pad &, const std::string &)>;
  explicit Lezer(Terug terug, bool lijsten = false) : terug_(std::move(terug)), met_lijsten_(lijsten) {}

  void voer(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) this->teken_(s[i]);
  }
  bool klaar() const { return this->begonnen_ && !this->kapot_ && this->diep_ == 0; }

 protected:
  static constexpr size_t MAX = 128;

  void teken_(char c) {
    if (this->in_tekst_) {
      if (this->escape_) {
        this->escape_ = false;
        this->erbij_(c == 'n' || c == 't' || c == 'r' ? ' ' : c);
      } else if (c == '\\') {
        this->escape_ = true;
      } else if (c == '"') {
        this->in_tekst_ = false;
        if (this->sleutel_) {
          for (size_t i = this->diep_; i < 4; i++) this->pad_[i].clear();
          if (this->diep_ >= 1 && this->diep_ <= 4) this->pad_[this->diep_ - 1] = this->tekst_;
        } else {
          this->meld_();
        }
        this->tekst_.clear();
      } else {
        this->erbij_(c);
      }
      return;
    }
    switch (c) {
      case '"': this->in_tekst_ = true; this->tekst_.clear(); break;
      case '{':
      case '[':
        this->begonnen_ = true;
        this->diep_++;
        if (c == '[' && !this->lijst_ && !this->met_lijsten_) this->lijst_ = this->diep_;
        if (this->diep_ <= 4) {
          this->nr_[this->diep_ - 1] = c == '[' ? 0 : -1;
          this->nummer_();
        }
        this->sleutel_ = c == '{';
        break;
      case '}':
      case ']':
        this->einde_();
        if (this->diep_ == 0) { this->kapot_ = true; break; }
        if (this->lijst_ == this->diep_) this->lijst_ = 0;
        this->diep_--;
        break;
      case ':': this->sleutel_ = false; break;
      case ',':
        this->einde_();
        this->sleutel_ = !(this->diep_ >= 1 && this->diep_ <= 4 && this->nr_[this->diep_ - 1] >= 0);
        if (!this->sleutel_) {
          this->nr_[this->diep_ - 1]++;
          this->nummer_();
        }
        break;
      case ' ': case '\n': case '\r': case '\t': break;
      default: this->erbij_(c);
    }
  }
  void nummer_() {
    for (size_t i = this->diep_; i < 4; i++) this->pad_[i].clear();
    const int n = this->nr_[this->diep_ - 1];
    this->pad_[this->diep_ - 1] = n < 0 ? "" : std::to_string(n);
  }
  void erbij_(char c) { if (this->tekst_.size() < MAX) this->tekst_ += c; }
  void einde_() {  // getal, true, false of null loopt door tot een komma of haakje
    if (!this->tekst_.empty()) this->meld_();
    this->tekst_.clear();
  }
  void meld_() {
    if (!this->lijst_ && this->diep_ >= 1 && this->diep_ <= 4) this->terug_(this->pad_, this->tekst_);
  }

  Terug terug_;
  Pad pad_;
  std::string tekst_;
  size_t diep_ = 0, lijst_ = 0;
  std::array<int, 4> nr_{};  // volgnummer in een lijst, -1 in een object
  bool met_lijsten_;
  bool in_tekst_ = false, escape_ = false, sleutel_ = false, begonnen_ = false, kapot_ = false;
};

class Motor {
 public:
  Motor(Transport transport, Namen namen, HoesLader lader = nullptr)
      : transport_(std::move(transport)), namen_(std::move(namen)), lader_(std::move(lader)) {}

  // Vanaf het scherm. json is een complete JSON-waarde, bijvoorbeeld 0.5 of "color" met aanhalingstekens.
  void zet(Dev d, const std::string &cap, const std::string &json, uint32_t nu) {
    if (!mag_zetten(d, cap)) return;
    std::lock_guard<std::mutex> slot(this->slot_);
    auto &q = this->rij_;
    q.erase(std::remove_if(q.begin(), q.end(),
                           [&](const Opdracht &o) { return o.soort == Soort::ZET && o.nr == (uint8_t) d && o.cap == cap; }),
            q.end());
    q.push_back({Soort::ZET, (uint8_t) d, cap, json, nu});
  }
  void mood(uint8_t i, uint32_t nu) { this->start_(Soort::MOOD, i, this->namen_.moods.size(), nu); }
  void flow(uint8_t i, uint32_t nu) { this->start_(Soort::FLOW, i, this->namen_.flows.size(), nu); }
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
    this->kijk_muziek_(nu);
    if (auto o = this->volgende_opdracht_(nu)) {
      this->voer_uit_(*o, nu);
      return true;
    }
    if (this->wacht_ && (int32_t) (nu - this->wacht_tot_) < 0) return false;
    if (this->lijst_nodig_ && (!this->lijst_gehad_ || nu - this->lijst_op_ >= 60000)) {
      this->lees_apparaten_(nu);
      return true;
    }
    if (!this->lijst_gehad_) return false;
    for (size_t i = 0; i < N_DEV; i++) {
      if (!this->id_[i].empty() && this->aan_de_beurt_(i, nu)) {
        this->lees_(i, nu);
        return true;
      }
    }
    return this->laad_hoes_(nu);
  }

  static bool mag_zetten(Dev d, const std::string &cap) {
    auto in = [&](std::initializer_list<const char *> l) {
      return std::any_of(l.begin(), l.end(), [&](const char *c) { return cap == c; });
    };
    if (d < Dev::THERMOSTAAT)
      return in({"onoff", "dim", "light_hue", "light_saturation", "light_temperature", "light_mode"});
    if (d == Dev::MUZIEK) return in({"speaker_playing", "speaker_prev", "speaker_next", "volume_set"});
    return d == Dev::THERMOSTAAT && in({"target_temperature", "nest_thermostat_mode", "nest_thermostat_eco"});
  }

 protected:
  static constexpr uint32_t OPDRACHT_MAX_MS = 10000;  // ouder: weggooien, anders gaat na een storing ineens een lamp aan
  static constexpr uint32_t TERUGLEZEN_MS = 3200;     // net na de rust in paneel::Waarde

  enum class Soort : uint8_t { ZET, MOOD, FLOW };
  struct Opdracht {
    Soort soort;
    uint8_t nr;
    std::string cap, json;
    uint32_t op;
  };

  void start_(Soort s, uint8_t i, size_t aantal, uint32_t nu) {
    if (i >= aantal) return;
    std::lock_guard<std::mutex> slot(this->slot_);
    this->rij_.push_back({s, i, "", "", nu});
  }

  std::optional<Opdracht> volgende_opdracht_(uint32_t nu) {
    std::lock_guard<std::mutex> slot(this->slot_);
    auto &q = this->rij_;
    q.erase(std::remove_if(q.begin(), q.end(),
                           [&](const Opdracht &o) { return (int32_t) (nu - o.op) > (int32_t) OPDRACHT_MAX_MS; }),
            q.end());
    if (q.empty() || !this->lijst_gehad_ || this->status_ == Status::GEWEIGERD) return std::nullopt;
    Opdracht o = q.front();
    q.erase(q.begin());
    return o;
  }

  void voer_uit_(const Opdracht &o, uint32_t nu) {
    Verzoek v{"POST", "", "{}"};
    if (o.soort == Soort::ZET) {
      if (!this->id_[o.nr].empty())
        v = {"PUT", APPARATEN + this->id_[o.nr] + "/capability/" + o.cap, "{\"value\":" + o.json + "}"};
    } else {
      const bool mood = o.soort == Soort::MOOD;
      std::string naam = mood ? this->namen_.moods[o.nr] : this->namen_.flows[o.nr];
      const bool gewoon = !mood && naam.compare(0, 7, "gewoon:") == 0;
      if (gewoon) naam.erase(0, 7);
      const std::string basis = mood ? "/api/manager/moods/mood/" : gewoon ? "/api/manager/flow/flow/" : "/api/manager/flow/advancedflow/";
      const std::string id = this->zoek_id_(basis, naam, nu);
      if (!id.empty()) v.pad = basis + id + (mood ? "/set" : "/trigger");
    }
    const bool gelukt = !v.pad.empty() && this->vraag_(v, [](const char *, size_t) {}, nu, nullptr);
    if (!gelukt) this->meld_({{o.soort == Soort::ZET ? (Dev) o.nr : Dev::AANTAL, "mislukt", "true"}});
    // Teruglezen, ook als het mislukte: het scherm moet de echte stand tonen.
    for (size_t i = 0; i < N_DEV; i++) {
      if (o.soort == Soort::ZET ? i != o.nr : i >= (size_t) Dev::ROOK) continue;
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
    const bool melder = i >= (size_t) Dev::ROOK && i <= (size_t) Dev::ZOLDERDEUR;
    if (!melder && !wakker) return false;
    if (i == (size_t) Dev::WEER) return nu - this->laatst_[i] >= 900000;
    if (i == (size_t) Dev::MUZIEK && this->open_) return nu - this->laatst_[i] >= 5000;
    return nu - this->laatst_[i] >= ((melder && wakker) || i == (size_t) Dev::MUZIEK ? 10000u : 30000u);
  }

  void lees_(size_t i, uint32_t nu) {
    std::vector<Melding> nieuw;
    std::string nummer, album, plaatje, positie, tijdstip;
    const Dev d = (Dev) i;
    Lezer lezer([&](const Pad &p, const std::string &w) {
      if (d == Dev::WEER) {
        if (p[1].empty() && (p[0] == "temperature" || p[0] == "state" || p[0] == "iconId")) nieuw.push_back({d, p[0], w});
        if (p[0] == "forecastHourly" && !p[2].empty() && p[3].empty()) nieuw.push_back({d, "uur" + p[1] + "." + p[2], w});
        if (p[0] == "forecast" && !p[2].empty() && p[3].empty()) nieuw.push_back({d, "dag" + p[1] + "." + p[2], w});
        return;
      }
      if (p[0] == "available" && p[1].empty()) nieuw.push_back({d, "available", w});
      if (p[0] == "capabilitiesObj" && p[2] == "value" && p[3].empty()) nieuw.push_back({d, p[1], w});
      if (d != Dev::MUZIEK) return;
      if (p[0] == "images" && p[1] == "0" && p[2] == "imageObj" && p[3] == "url") plaatje = w;
      if (p[1] == "speaker_track" && p[2] == "value") nummer = w;
      if (p[1] == "speaker_album" && p[2] == "value") album = w;
      if (p[1] == "speaker_position" && p[2] == "value") positie = w;
      if (p[1] == "speaker_position" && p[2] == "lastUpdated") tijdstip = w;
    }, d == Dev::WEER || d == Dev::MUZIEK);
    int code = 0;
    const bool bijzaak = d == Dev::WEER || d == Dev::MUZIEK;
    if (this->vraag_({"GET", d == Dev::WEER ? "/api/manager/weather/weather" : APPARATEN + this->id_[i], ""}, [&](const char *s, size_t n) { lezer.voer(s, n); }, nu, &code,
                     [&] { return lezer.klaar(); }, bijzaak)) {
      if (d == Dev::WEER) nieuw.push_back({d, "available", "true"});
      if (d == Dev::MUZIEK) {
        if (!positie.empty() && !tijdstip.empty()) nieuw.push_back({d, "positie", positie + " " + tijdstip});
        const std::string sleutel = nummer + "\n" + album + "\n" + plaatje;
        if (sleutel != this->hoes_van_) {
          this->hoes_van_ = sleutel;
          this->hoes_pad_ = plaatje.compare(0, PLAATJES.size(), PLAATJES) == 0 && goed_id_(plaatje.substr(PLAATJES.size())) ? plaatje : "";
          this->hoes_opnieuw_(nu);
          nieuw.push_back({d, "hoes", "weg"});
        }
      }
      this->meld_(nieuw);
    } else if (bijzaak && code > 0) {  // geen reden om heel Homey weg te melden
      this->meld_({{d, "available", "false"}});
      if (code == 404 && d == Dev::MUZIEK) this->lijst_nodig_ = true;
    } else if (code == 404) {  // opnieuw gekoppeld in Homey: dan heeft het een ander ID
      this->lijst_nodig_ = true;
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
    if (this->open_) this->gelezen_[(size_t) Dev::MUZIEK] = false;  // meteen verse gegevens
    else this->meld_({{Dev::MUZIEK, "hoes", "weg"}});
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
      this->meld_({{Dev::MUZIEK, "hoes", "nieuw"}});
    } else {
      if (!stop()) this->hoes_pogingen_++;
      this->hoes_op_ = nu + 1000;
    }
    return true;
  }

  static std::string netjes_(const std::string &s) {
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    if (a == std::string::npos) return "";
    std::string r = s.substr(a, b - a + 1);
    for (char &c : r) if (c >= 'A' && c <= 'Z') c += 32;
    return r;
  }
  static bool goed_id_(const std::string &s) {
    return !s.empty() && s.size() <= 64 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::string::npos;
  }
  static Lezer namenlezer_(std::function<void(const std::string &id, const std::string &naam)> f) {
    return Lezer([f = std::move(f)](const Pad &p, const std::string &w) {
      if (p[1] == "name" && p[2].empty() && goed_id_(p[0])) f(p[0], netjes_(w));
    });
  }

  void lees_apparaten_(uint32_t nu) {
    std::array<std::string, N_DEV> gevonden;
    std::string bezig, naam, soort;
    Lezer lezer([&](const Pad &p, const std::string &w) {
      if (!p[2].empty() || (p[1] != "name" && p[1] != "class") || !goed_id_(p[0])) return;
      if (p[0] != bezig) {
        bezig = p[0];
        naam.clear();
        soort.clear();
      }
      (p[1] == "name" ? naam : soort) = netjes_(w);
      if (naam.empty()) return;
      for (size_t i = 0; i < N_DEV; i++) {
        const std::string wens = netjes_(this->namen_.apparaat[i]);
        if (naam == wens || (!soort.empty() && soort + ":" + naam == wens)) gevonden[i] = p[0];
      }
    });
    if (!this->vraag_({"GET", APPARATEN, ""}, [&](const char *s, size_t n) { lezer.voer(s, n); }, nu, nullptr,
                      [&] { return lezer.klaar(); }))
      return;
    gevonden[(size_t) Dev::WEER] = "weer";
    std::vector<Melding> weg;
    for (size_t i = 0; i < N_DEV; i++) {
      if (gevonden[i].empty()) weg.push_back({(Dev) i, "available", "false"});
      if (gevonden[i] != this->id_[i]) this->gelezen_[i] = false;
    }
    this->id_ = gevonden;
    this->lijst_gehad_ = true;
    this->lijst_nodig_ = false;
    this->lijst_op_ = nu;
    this->meld_(weg);
  }

  std::string zoek_id_(const std::string &basis, const std::string &naam, uint32_t nu) {
    const std::string sleutel = basis + naam;
    auto bekend = this->start_ids_.find(sleutel);
    if (bekend != this->start_ids_.end()) return bekend->second;
    std::string id;
    auto lezer = namenlezer_([&](const std::string &i, const std::string &n) { if (n == netjes_(naam)) id = i; });
    if (!this->vraag_({"GET", basis, ""}, [&](const char *s, size_t n) { lezer.voer(s, n); }, nu, nullptr,
                      [&] { return lezer.klaar(); }))
      return "";
    if (!id.empty()) this->start_ids_[sleutel] = id;
    return id;
  }

  /// Doet het verzoek en houdt bij of Homey bereikbaar is. 404 is een antwoord, dus geen storing.
  bool vraag_(const Verzoek &v, const Ontvanger &uit, uint32_t nu, int *code,
              const std::function<bool()> &compleet = [] { return true; }, bool bijzaak = false) {
    const int c = this->transport_(v, uit);
    if (code) *code = c;
    const bool goed = c >= 200 && c < 300 && compleet();
    std::lock_guard<std::mutex> slot(this->slot_);
    if (goed || c == 404 || (bijzaak && c > 0)) {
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
  Namen namen_;
  HoesLader lader_;

  // Gedeeld tussen het scherm en de netwerktaak, bewaakt door slot_
  mutable std::mutex slot_;
  std::vector<Opdracht> rij_;
  std::vector<Melding> uit_;
  Status status_ = Status::GEEN_VERBINDING;
  bool wakker_ = true, muziek_ = false;

  // Alleen van de netwerktaak
  std::array<std::string, N_DEV> id_;
  std::map<std::string, std::string> start_ids_;
  std::array<uint32_t, N_DEV> laatst_{}, vroeg_op_{};
  std::array<bool, N_DEV> gelezen_{}, vroeg_{};
  bool lijst_nodig_ = true, lijst_gehad_ = false, wacht_ = false;
  uint32_t lijst_op_ = 0, wacht_tot_ = 0;
  std::string hoes_van_, hoes_pad_;  // bij welk nummer de hoes hoort en waar hij staat
  bool open_ = false, hoes_klaar_ = false;
  uint32_t hoes_op_ = 0;
  int fouten_ = 0, hoes_pogingen_ = 0;
};

}  // namespace esphome::homey
