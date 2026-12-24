#include "../components/homey/motor.h"

#undef NDEBUG
#include <cassert>
#include <cstdio>

using namespace esphome::homey;

static const char *const LIJST =
    R"({"aa-1":{"id":"aa-1","name":"Hanglamp","data":{"id":"x","name":"Fout"},"capabilities":["dim","onoff"]},)"
    R"("aa-2":{"id":"aa-2","name":"Midden \"links\"","icon":null},)"
    R"("aa-3":{"id":"aa-3","settings":{"a":[1,{"name":"Ook fout"}]},"name":"Woonkamer Thermostaat "},)"
    R"("aa-4":{"id":"aa-4","name":"Rookmelder"},"../kwaad":{"name":"Voordeur"}})";

// Doet alsof het Homey is: vast antwoord per pad, met instelbare status.
struct Nep {
  int status = 200;
  std::string apparaat = R"({"id":"x","available":true,"capabilitiesObj":{"onoff":{"id":"onoff","value":true,"min":0},)"
                         R"("dim":{"value":0.25,"title":"Dim"},"light_mode":{"value":"color"},"light_hue":{"value":null}}})";
  std::vector<Verzoek> log;
  Transport transport() {
    return [this](const Verzoek &v, const Ontvanger &uit) {
      if (v.pad == "/api/manager/weather/weather" && status == 200) return uit("{}", 2), 200;
      log.push_back(v);
      if (status != 200) return status;
      std::string a = v.methode != std::string("GET")              ? "true"
                      : v.pad == "/api/manager/devices/device/"    ? LIJST
                      : v.pad == "/api/manager/moods/mood/"        ? R"({"bb-1":{"name":"Warm licht"}})"
                      : v.pad == "/api/manager/flow/advancedflow/" ? R"({"cc-1":{"name":"Slapen"}})"
                      : v.pad == "/api/manager/flow/flow/"         ? R"({"dd-1":{"name":"SF | Feller","trigger":{"id":"x","name":"SF | Zachter"},"actions":[{"name":"SF | Zachter"}]},"dd-2":{"name":"SF | Zachter"}})"
                                                                   : apparaat;
      for (size_t i = 0; i < a.size(); i += 7) uit(a.data() + i, std::min<size_t>(7, a.size() - i));  // in stukjes
      return 200;
    };
  }
  int aantal(const std::string &methode) const {
    int n = 0;
    for (auto &v : log) n += v.methode == methode;
    return n;
  }
};

static Namen namen() {
  Namen n;
  n.apparaat[(int) Dev::HANGLAMP] = "hanglamp";
  n.apparaat[(int) Dev::MIDDEN] = "Midden \"links\"";
  n.apparaat[(int) Dev::THERMOSTAAT] = "Woonkamer thermostaat";
  n.apparaat[(int) Dev::ROOK] = "Rookmelder";
  n.apparaat[(int) Dev::VOORDEUR] = "Voordeur";
  n.moods = {"Warm licht", "Bestaat niet"};
  n.flows = {"Slapen"};
  return n;
}

static void loop(Motor &m, uint32_t nu, int keer = 40) {
  while (keer-- && m.stap(nu)) {}
}
static std::string zoek(const std::vector<Melding> &ms, Dev d, const std::string &cap) {
  std::string r = "(niets)";
  for (auto &x : ms) if (x.dev == d && x.cap == cap) r = x.waarde;
  return r;
}

static void lezen() {
  Nep nep;
  Motor m(nep.transport(), namen());
  assert(m.status() == Status::GEEN_VERBINDING);  // nog niets gelezen: niet doen alsof het klopt
  loop(m, 1000);
  assert(m.status() == Status::OK);
  // Lijst, daarna alleen gevonden apparaten. Een vreemd ID komt nooit in een webadres.
  assert(nep.log[0].pad == "/api/manager/devices/device/" && nep.log.size() == 5);
  for (auto &v : nep.log) assert(v.pad.find("..") == std::string::npos);
  auto ms = m.ophalen();
  assert(zoek(ms, Dev::HANGLAMP, "dim") == "0.25" && zoek(ms, Dev::HANGLAMP, "onoff") == "true");
  assert(zoek(ms, Dev::HANGLAMP, "light_mode") == "color" && zoek(ms, Dev::HANGLAMP, "light_hue") == "null");
  assert(zoek(ms, Dev::HANGLAMP, "available") == "true");
  assert(zoek(ms, Dev::VOORDEUR, "available") == "false" && zoek(ms, Dev::LINKS, "available") == "false");
  assert(m.ophalen().empty());
}

static void ritme() {
  Nep nep;
  Motor m(nep.transport(), namen());
  m.actief(true);
  loop(m, 1000);
  auto n = [&](uint32_t t) { nep.log.clear(); loop(m, t); return nep.log.size(); };
  assert(n(5000) == 0);
  assert(n(11100) == 1);                 // na 10 s alleen de rookmelder
  assert(n(31200) == 4);                 // na 30 s alles
  m.actief(false);
  assert(n(45000) == 0);
  assert(n(61300) == 1);                 // slapend: alleen rook, elke 30 s
  m.actief(true);
  assert(n(61400) == 3);                 // wakker: lampen en thermostaat meteen weer actueel
}

static void ritme_over_nul() {           // millis() begint na 49 dagen opnieuw
  Nep nep;
  Motor m(nep.transport(), namen());
  loop(m, 0xFFFFF000u);
  nep.log.clear();
  loop(m, 0xFFFFF800u);
  assert(nep.log.empty());
  loop(m, 0x00003000u);
  assert(nep.log.size() == 1);
}

static void opdrachten() {
  Nep nep;
  Motor m(nep.transport(), namen());
  loop(m, 1000);
  nep.log.clear();
  // Snel vegen: alleen de laatste stand, en opdrachten gaan voor lezen.
  m.zet(Dev::MIDDEN, "dim", "0.1", 32000);
  m.zet(Dev::MIDDEN, "onoff", "true", 32000);
  m.zet(Dev::MIDDEN, "dim", "0.2", 32050);
  m.zet(Dev::MIDDEN, "dim", "0.3", 32100);
  loop(m, 32200, 2);
  assert(nep.log.size() == 2 && nep.aantal("PUT") == 2);
  assert(nep.log[0].pad == "/api/manager/devices/device/aa-2/capability/onoff");
  assert(nep.log[1].pad == "/api/manager/devices/device/aa-2/capability/dim" && nep.log[1].body == R"({"value":0.3})");
  // Alleen lampen en thermostaat, alleen bekende onderdelen.
  nep.log.clear();
  m.zet(Dev::ROOK, "onoff", "true", 32300);
  m.zet(Dev::HANGLAMP, "target_temperature", "20", 32300);
  m.zet(Dev::THERMOSTAAT, "onoff", "false", 32300);
  m.zet(Dev::HANGLAMP, "../x", "1", 32300);
  loop(m, 32300);
  assert(nep.aantal("PUT") == 0);
  // Na een opdracht wordt de lamp na ruim 3 s teruggelezen; eerder springt de waarde terug.
  m.zet(Dev::HANGLAMP, "dim", "0.5", 33000);
  loop(m, 33000);
  nep.log.clear();
  loop(m, 35000);
  assert(nep.log.empty());
  loop(m, 36300);
  assert(nep.log.size() == 2 && nep.log[0].pad == "/api/manager/devices/device/aa-1");  // en aa-2 van daarnet
}

static void oude_opdracht() {            // na een storing gaan niet ineens lampen aan
  Nep nep;
  Motor m(nep.transport(), namen());
  loop(m, 1000);
  m.zet(Dev::HANGLAMP, "onoff", "true", 2000);
  m.mood(0, 2000);
  nep.log.clear();
  loop(m, 12500);
  assert(nep.aantal("PUT") == 0 && nep.aantal("POST") == 0);
}

static void storing() {
  Nep nep;
  Motor m(nep.transport(), namen());
  loop(m, 1000);
  nep.status = 0;
  loop(m, 32000, 1);
  loop(m, 32000, 1);
  assert(m.status() == Status::OK);      // twee missers zijn nog geen storing
  loop(m, 32000, 1);
  assert(m.status() == Status::GEEN_VERBINDING);
  auto n = [&](uint32_t t) { nep.log.clear(); loop(m, t); return nep.log.size(); };
  assert(n(36900) == 0 && n(37000) == 1);    // 5 s
  assert(n(46900) == 0 && n(47000) == 1);    // 10 s
  assert(n(66900) == 0 && n(67000) == 1);    // 20 s
  assert(n(107000) == 1);                    // 40 s
  assert(n(166900) == 0 && n(167000) == 1);  // 60 s, niet langer
  assert(n(227000) == 1);
  // Een tik op het scherm mag het meteen proberen, maar wordt niet herhaald.
  m.zet(Dev::HANGLAMP, "onoff", "true", 228000);
  assert(n(228000) == 1 && n(228100) == 0);
  nep.status = 200;
  assert(n(288100) >= 3 && m.status() == Status::OK);
  // Een fout van Homey zelf telt ook, een halve lijst is geen lijst.
  nep.status = 500;
  loop(m, 400000, 3);
  assert(m.status() == Status::GEEN_VERBINDING);
}

static void geweigerd() {
  Nep nep;
  Motor m(nep.transport(), namen());
  loop(m, 1000);
  nep.status = 401;
  loop(m, 32000);
  assert(m.status() == Status::GEWEIGERD);
  nep.log.clear();
  m.zet(Dev::HANGLAMP, "onoff", "true", 40000);
  loop(m, 40000);
  assert(nep.log.empty());               // ook geen opdrachten: hooguit een poging per minuut
  loop(m, 92000);
  assert(nep.log.size() == 1);
  nep.status = 200;
  loop(m, 152000);
  assert(m.status() == Status::OK);
}

static void half_antwoord() {
  Nep nep;
  nep.apparaat = R"({"available":true,"capabilitiesObj":{"dim":{"value":0.2)";
  Motor m(nep.transport(), namen());
  loop(m, 1000);
  assert(m.status() == Status::GEEN_VERBINDING);
  assert(zoek(m.ophalen(), Dev::HANGLAMP, "available") == "(niets)");
}

static void opnieuw_gekoppeld() {        // apparaat opnieuw gekoppeld in Homey: nieuw ID, dus lijst opnieuw
  Nep nep;
  Motor m(nep.transport(), namen());
  loop(m, 1000);
  nep.status = 404;
  loop(m, 32000, 1);
  nep.status = 200;
  nep.log.clear();
  loop(m, 93000);
  assert(nep.log[0].pad == "/api/manager/devices/device/" && m.status() == Status::OK);
}

static void moods_en_flows() {
  Nep nep;
  Motor m(nep.transport(), namen());
  loop(m, 1000);
  nep.log.clear();
  m.mood(0, 1500);
  loop(m, 1500);
  assert(nep.log.size() == 2 && nep.log[1].methode == std::string("POST"));
  assert(nep.log[1].pad == "/api/manager/moods/mood/bb-1/set");
  nep.log.clear();
  m.flow(0, 1600);
  m.mood(1, 1600);                       // onbekende mood: geen verzoek om iets te zetten
  m.mood(9, 1600);
  loop(m, 1600);
  assert(nep.aantal("POST") == 1);
  bool gezien = false;
  for (auto &v : nep.log) gezien |= v.pad == "/api/manager/flow/advancedflow/cc-1/trigger";
  assert(gezien);
}

// Homey kent gewone en geavanceerde flows, elk met een eigen adres
static void gewone_flow() {
  Nep nep;
  Namen n = namen();
  n.flows = {"Slapen", "gewoon:SF | Zachter"};
  Motor m(nep.transport(), n);
  loop(m, 1000);
  m.ophalen();
  nep.log.clear();
  m.flow(1, 1100); m.flow(1, 1100);  // twee keer tikken is twee keer starten, de lijst halen we een keer
  loop(m, 1100);
  assert(nep.log.size() == 3 && nep.log[0].pad == "/api/manager/flow/flow/" && nep.aantal("POST") == 2);
  assert(nep.log[2].pad == "/api/manager/flow/flow/dd-2/trigger");
  assert(zoek(m.ophalen(), Dev::AANTAL, "mislukt") == "(niets)");
}

static void lange_tekst() {              // een groot icoon in de lijst mag het geheugen niet vullen
  size_t langste = 0;
  Lezer l([&](const Pad &, const std::string &w) { langste = std::max(langste, w.size()); });
  std::string s = R"({"a":")" + std::string(50000, 'x') + R"("})";
  l.voer(s.data(), s.size());
  assert(l.klaar() && langste <= 128);
  Lezer diep([](const Pad &, const std::string &) {});
  std::string d = std::string(500, '[') + std::string(500, ']');
  diep.voer(d.data(), d.size());
  assert(diep.klaar());
  Lezer kapot([](const Pad &, const std::string &) {});
  kapot.voer("]]}}", 4);
  assert(!kapot.klaar());
}

static void soort_en_weer() {
  Nep nep;
  std::string lijst = R"({"a1":{"id":"a1","class":"camera","name":"Woonkamer"},"a2":{"id":"a2","name":"Woonkamer","class":"speaker"},)"
                      R"("a3":{"id":"a3","name":"Hanglamp","class":"light"}})";
  std::string weer = R"({"state":"Lichte regen","temperature":11.1,"iconId":"rain_light_night","screensaver":{"frames":[1,[2,3]]},)"
                     R"("forecastHourly":[{"time":1798135200,"temperature":10.4,"iconId":"x"},{"time":1798138800,"temperature":9}],)"
                     R"("forecast":[{"time":1798196400,"temperatureMin":5.2,"temperatureMax":8.5}]})";
  int weercode = 200;
  Namen n;
  n.apparaat[(int) Dev::HANGLAMP] = "Hanglamp";
  n.apparaat[(int) Dev::MUZIEK] = "speaker:Woonkamer";
  Motor m([&](const Verzoek &v, const Ontvanger &uit) {
    nep.log.push_back(v);
    const bool w = v.pad == "/api/manager/weather/weather";
    if (w && weercode != 200) return weercode;
    const std::string a = w ? weer : v.pad == "/api/manager/devices/device/" ? lijst : nep.apparaat;
    uit(a.data(), a.size());
    return 200;
  }, n);
  loop(m, 1000);
  auto ms = m.ophalen();
  assert(nep.log.size() == 4 && nep.log[2].pad == "/api/manager/devices/device/a2");
  assert(zoek(ms, Dev::WEER, "temperature") == "11.1" && zoek(ms, Dev::WEER, "state") == "Lichte regen");
  assert(zoek(ms, Dev::WEER, "uur0.temperature") == "10.4" && zoek(ms, Dev::WEER, "uur1.time") == "1798138800");
  assert(zoek(ms, Dev::WEER, "dag0.temperatureMin") == "5.2" && zoek(ms, Dev::WEER, "dag0.time") == "1798196400");
  // Weer is bijzaak: een storing daar is geen storing van Homey, en wordt niet meteen herhaald
  weercode = 500;
  nep.log.clear();
  loop(m, 902000);
  int keer = 0;
  for (auto &v : nep.log) keer += v.pad == "/api/manager/weather/weather";
  assert(keer == 1 && m.status() == Status::OK && zoek(m.ophalen(), Dev::WEER, "available") == "false");
  nep.log.clear();
  m.zet(Dev::MUZIEK, "volume_set", "0.2", 903000);
  m.zet(Dev::MUZIEK, "onoff", "true", 903000);
  loop(m, 903000);
  assert(nep.aantal("PUT") == 1);
  nep.log.clear();
  loop(m, 906300);
  assert(nep.log.size() == 1 && nep.log[0].pad == "/api/manager/devices/device/a2");
}

// De albumhoes: alleen als Muziek open is, na de gegevens, en nooit ten koste van een opdracht
static void hoes() {
  std::string nummer = "Een", plaatje = "/api/image/ab-12", tijd = "1798135200123";
  std::vector<std::string> log;
  int lukt = 1;
  Namen n;
  n.apparaat[(int) Dev::MUZIEK] = "speaker:Woonkamer";
  Motor *mp = nullptr;
  bool tik_tijdens = false;
  Motor m([&](const Verzoek &v, const Ontvanger &uit) {
    log.push_back(v.methode + (" " + v.pad));
    const std::string a = v.pad == "/api/manager/devices/device/" ? R"({"a2":{"id":"a2","name":"Woonkamer","class":"speaker"}})"
                          : v.pad == "/api/manager/weather/weather" ? "{}"
                          : R"({"available":true,"images":[{"id":"q","imageObj":{"id":"ab","url":")" + plaatje + R"("}},{"imageObj":{"url":"/api/image/tweede"}}],)"
                            R"("capabilitiesObj":{"speaker_position":{"value":42,"lastUpdated":)" + tijd + R"(},"speaker_track":{"value":")" + nummer +
                            R"("},"speaker_album":{"value":"Plaat"}}})";
    uit(a.data(), a.size());
    return 200;
  }, n, [&](const std::string &pad, const std::function<bool()> &stop) {
    log.push_back("HOES " + pad);
    if (tik_tijdens) mp->zet(Dev::MUZIEK, "speaker_next", "true", 20000);
    return !stop() && lukt;
  });
  mp = &m;
  auto hoezen = [&] { int k = 0; for (auto &l : log) k += l.rfind("HOES", 0) == 0; return k; };
  loop(m, 1000);
  auto ms = m.ophalen();
  assert(zoek(ms, Dev::MUZIEK, "positie") == "42 1798135200123" && zoek(ms, Dev::MUZIEK, "speaker_track") == "Een");
  loop(m, 5000);
  assert(hoezen() == 0);                              // Muziek is niet open
  m.muziek_open(true);
  loop(m, 6000);
  assert(log.back() == "GET /api/manager/devices/device/a2");  // meteen verse gegevens
  loop(m, 6600);
  assert(log.back() == "HOES /api/image/ab-12" && zoek(m.ophalen(), Dev::MUZIEK, "hoes") == "nieuw");
  log.clear(); loop(m, 11100);
  assert(hoezen() == 0 && log.size() == 1);           // open: elke 5 tellen lezen, hoes niet opnieuw
  nummer = "Twee"; loop(m, 16200);
  assert(zoek(m.ophalen(), Dev::MUZIEK, "hoes") == "weg");
  // Een tik tijdens het laden gaat voor; dat telt niet als mislukt
  log.clear(); tik_tijdens = true; loop(m, 20000, 1); tik_tijdens = false;
  assert(hoezen() == 1); loop(m, 20001, 1);
  assert(log.back() == "PUT /api/manager/devices/device/a2/capability/speaker_next");
  // Lukt het niet, dan drie keer en klaar. Homey zelf is dan niet weg.
  lukt = 0; log.clear();
  for (uint32_t t = 24000; t < 60000; t += 500) loop(m, t);
  assert(hoezen() == 3 && m.status() == Status::OK);
  // Dicht en weer open: opnieuw proberen
  lukt = 1; m.ophalen(); m.muziek_open(false); loop(m, 60100);
  assert(zoek(m.ophalen(), Dev::MUZIEK, "hoes") == "weg");
  m.muziek_open(true); log.clear(); loop(m, 61000); loop(m, 62000);
  assert(hoezen() == 1 && zoek(m.ophalen(), Dev::MUZIEK, "hoes") == "nieuw");
  // Alleen plaatjes van Homey zelf
  for (const char *fout : {"http://ergens/x", "/api/image/../x", "/api/image/", "//kwaad/api/image/x"}) {
    plaatje = fout; nummer += "!"; log.clear();
    loop(m, 70000); loop(m, 80000); m.muziek_open(false); loop(m, 80001); m.muziek_open(true); loop(m, 80002); loop(m, 81000);
    assert(hoezen() == 0);
  }
}

int main() {
  hoes();
  lezen(); ritme(); ritme_over_nul(); opdrachten(); oude_opdracht(); storing(); geweigerd();
  half_antwoord(); opnieuw_gekoppeld(); moods_en_flows(); gewone_flow(); lange_tekst(); soort_en_weer();
  puts("homey: alle tests geslaagd");
}
