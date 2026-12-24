#pragma once
// Wat er in de gekozen ruimte te bedienen valt. Homey levert het (zoeker.h), het scherm toont het (bediening.h).
// Hier staan nooit namen uit een bepaald huis: alles komt uit de Homey van wie het paneel gebruikt.
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace esphome::homey {

// Vaste plaatsen voor alles wat het paneel leest. Bedienen kan alleen lampen, zonwering, thermostaat en speaker.
namespace dev {
constexpr int N_LAMPEN = 16, N_ZON = 12, N_ROOK = 16, N_CONTACTEN = 32, N_FLOWS = 24, N_MOODS = 24, N_RUIMTES = 60;
constexpr int LAMP = 0, ZON = LAMP + N_LAMPEN, THERMOSTAAT = ZON + N_ZON, THERMOMETER = THERMOSTAAT + 1, MUZIEK = THERMOMETER + 1,
              WEER = MUZIEK + 1,  // geen apparaat, maar wordt net zo gelezen
              ROOK = WEER + 1, CONTACT = ROOK + N_ROOK, AANTAL = CONTACT + N_CONTACTEN;
constexpr int SLAAP = N_FLOWS;  // nummer van de flow voor Welterusten
}  // namespace dev

struct Ding {
  enum : uint8_t { DIM = 1, KLEUR = 2, WIT = 4, MODUS = 8, NEST = 16, STAND = 32, GEAVANCEERD = 64 };
  enum : uint8_t { POSITIE = 1, RICHTING = 2, SLUIT = 4 };  // zonwering: elke stand, omhoog/stop/omlaag, of alleen open en dicht
  std::string id, naam;
  uint8_t kan = 0;
  bool standaard = true;  // of het zonder vinkje van de gebruiker zichtbaar is
  explicit operator bool() const { return !this->id.empty(); }
  bool operator==(const Ding &a) const {
    return this->id == a.id && this->naam == a.naam && this->kan == a.kan && this->standaard == a.standaard;
  }
};
struct Ruimte {
  std::string id, naam;
  int diep = 0;  // hoe diep in de boom van Homey, voor het inspringen
  bool operator==(const Ruimte &a) const { return this->id == a.id && this->naam == a.naam && this->diep == a.diep; }
};
struct Inhoud {
  std::string id, naam;  // de gekozen ruimte; leeg als er nog geen is, of als hij niet meer bestaat
  bool recht = true;     // onwaar: de API-sleutel mag de ruimtes niet lezen
  std::vector<Ruimte> ruimtes;
  std::vector<Ding> lampen, zonwering, flows, moods;  // van de ruimte
  std::vector<Ding> contacten, rook;       // van het hele huis
  int meer_contacten = 0, meer_rook = 0;   // zoveel passen er niet in de lijst; dan nooit "Alles dicht" zeggen
  Ding thermostaat, thermometer, speaker, slaap;
  bool operator==(const Inhoud &a) const {
    return this->id == a.id && this->naam == a.naam && this->recht == a.recht && this->ruimtes == a.ruimtes &&
           this->lampen == a.lampen && this->zonwering == a.zonwering && this->meer_contacten == a.meer_contacten &&
           this->meer_rook == a.meer_rook && this->flows == a.flows && this->moods == a.moods && this->contacten == a.contacten &&
           this->rook == a.rook && this->thermostaat == a.thermostaat && this->thermometer == a.thermometer &&
           this->speaker == a.speaker && this->slaap == a.slaap;
  }
};

/// Kort kenmerk van een ID, om vinkjes en apparaten klein te bewaren.
inline uint32_t kenmerk(const std::string &s) {
  uint32_t h = 2166136261u;
  for (unsigned char c : s) h = (h ^ c) * 16777619u;
  return h;
}

inline std::string kaal(const std::string &s) {  // zonder spaties eromheen
  const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
inline std::string netjes(const std::string &s) {  // om namen te vergelijken
  std::string r = kaal(s);
  for (char &c : r) if (c >= 'A' && c <= 'Z') c += 32;
  return r;
}
/// "SF | Lampen aan -> Zet alles aan" wordt "Lampen aan".
inline std::string flownaam(const std::string &s) {
  std::string r = s;
  for (const char *pijl : {"->", "=>", "→"}) {
    const size_t p = r.find(pijl);
    if (p != std::string::npos && !kaal(r.substr(0, p)).empty()) r.resize(p);
  }
  const size_t p = r.rfind('|');
  if (p != std::string::npos && !kaal(r.substr(p + 1)).empty()) r = r.substr(p + 1);
  return kaal(r);
}
/// "Beneden · Eten" wordt "Eten": onder een rondje is weinig plaats.
inline std::string moodnaam(const std::string &s) {
  std::string r = s;
  for (const char *streep : {" · ", " | ", " - "}) {
    const size_t p = r.rfind(streep);
    if (p != std::string::npos) r = r.substr(p + std::string(streep).size());
  }
  return kaal(r).empty() ? kaal(s) : kaal(r);
}
/// "Voordeur sensor" wordt "Voordeur": in de balk staat "Voordeur open".
inline std::string deurnaam(const std::string &s) {
  std::string r = kaal(s);
  for (const char *weg : {" sensor", " contactsensor", " contact", " melder"}) {
    const std::string w = weg;
    if (r.size() > w.size() && netjes(r).compare(r.size() - w.size(), w.size(), w) == 0) r = kaal(r.substr(0, r.size() - w.size()));
  }
  return r;
}

/// "Rookmelder zolder" wordt "Zolder": in de lijst met rookmelders staat dat woord al boven.
inline std::string meldernaam(const std::string &s) {
  std::string r = kaal(s);
  for (const char *weg : {"rookmelder", "rooksensor", "rauchmelder", "smoke detector", "smoke sensor", "smoke alarm"}) {
    const std::string w = weg;
    const size_t p = netjes(r).find(w);
    if (p == std::string::npos) continue;
    std::string over = kaal(r.substr(0, p) + r.substr(p + w.size()));
    // "Rookmelder 1" en "Rookmelders gang" blijven heel: van "1" of "s gang" wordt niemand wijzer
    const bool los = p + w.size() == r.size() || r[p + w.size()] == ' ';
    if (!los || over.size() < 3) return r;
    if (over[0] >= 'a' && over[0] <= 'z') over[0] -= 32;
    return over;
  }
  return r;
}

}  // namespace esphome::homey
