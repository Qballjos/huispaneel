#include "../components/homey/motor.h"

#undef NDEBUG
#include <cassert>
#include <cstdio>

using namespace esphome::homey;

// Dezelfde plaatsen als in de lijst hieronder: lampen op alfabet
static constexpr int HANGLAMP = 0, MIDDEN = 1, THERMOSTAAT = dev::THERMOSTAAT, ROOK = dev::ROOK, MUZIEK = dev::MUZIEK, WEER = dev::WEER;

static const char *const LIJST =
    R"({"aa-1":{"id":"aa-1","name":"Hanglamp","zone":"z1","class":"light","data":{"id":"x","name":"Fout"},"capabilitiesObj":{"dim":{"value":1},"onoff":{"value":true}}},)"
    R"("aa-2":{"id":"aa-2","name":"Midden \"links\"","icon":null,"zone":"z1","class":"light","capabilitiesObj":{"dim":{"value":1},"onoff":{"value":true}}},)"
    R"("aa-3":{"id":"aa-3","settings":{"a":[1,{"name":"Ook fout"}]},"name":"Kamerthermostaat ","zone":"z1","class":"thermostat","capabilitiesObj":{"target_temperature":{"value":1}}},)"
    R"("aa-4":{"id":"aa-4","name":"Rookmelder","zone":"z2","class":"sensor","capabilitiesObj":{"alarm_smoke":{"value":false}}},)"
    R"("../kwaad":{"name":"Voordeur","zone":"z1","class":"light","capabilitiesObj":{"onoff":{"value":true}}}})";
static const char *const ZONES = R"({"z1":{"id":"z1","name":"Kamer","parent":null},"z2":{"id":"z2","name":"Zolder","parent":null}})";

// Doet alsof het Homey is: vast antwoord per pad, met instelbare status.
struct Nep {
  int status = 200, zonecode = 200;
  std::string lijst = LIJST;
  std::string apparaat = R"({"id":"x","available":true,"capabilitiesObj":{"onoff":{"id":"onoff","value":true,"min":0},)"
                         R"("dim":{"value":0.25,"title":"Dim"},"light_mode":{"value":"color"},"light_hue":{"value":null}}})";
  std::vector<Verzoek> log;
  Transport transport() {
    return [this](const Verzoek &v, const Ontvanger &uit) {
      if (v.pad == "/api/manager/weather/weather" && status == 200) return uit("{}", 2), 200;
      log.push_back(v);
      if (status != 200) return status;
      if (v.pad == "/api/manager/zones/zone/" && zonecode != 200) return zonecode;
      std::string a = v.methode != std::string("GET")              ? "true"
                      : v.pad == "/api/manager/devices/device/"    ? lijst
                      : v.pad == "/api/manager/zones/zone/"        ? ZONES
                      : v.pad == "/api/manager/flow/flowfolder/"   ? "{}"
                      : v.pad == "/api/manager/moods/mood/"        ? R"({"bb-1":{"name":"Warm licht","zone":"z1"}})"
                      : v.pad == "/api/manager/flow/advancedflow/" ? R"({"cc-1":{"name":"Welterusten","enabled":true,"cards":{"k":{"type":"start"}}}})"
                      : v.pad == "/api/manager/flow/flow/"         ? R"({"dd-1":{"name":"SF | Zachter","enabled":true,"trigger":{"id":"homey:manager:flow:programmatic_trigger"},"actions":[{"id":"homey:device:aa-1:dim"}]}})"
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

// Een motor die al weet waar hij staat en alles een keer gelezen heeft
static void begin(Motor &m, uint32_t nu = 1000, const char *ruimte = "z1") {
  m.ruimte(ruimte);
  for (int i = 0; i < 60 && m.stap(nu); i++) {}
  m.inhoud();
}
static void loop(Motor &m, uint32_t nu, int keer = 40) {
  while (keer-- && m.stap(nu)) {}
}
static std::string zoek(const std::vector<Melding> &ms, int d, const std::string &cap) {
  std::string r = "(niets)";
  for (auto &x : ms) if (x.dev == d && x.cap == cap) r = x.waarde;
  return r;
}

static void lezen() {
  Nep nep;
  Motor m(nep.transport());
  assert(m.status() == Status::GEEN_VERBINDING);  // nog niets gelezen: niet doen alsof het klopt
  begin(m);
  assert(m.status() == Status::OK);
  // Zes lijsten, daarna alleen wat er is. Een vreemd ID komt nooit in een webadres.
  assert(nep.log[0].pad == "/api/manager/zones/zone/" && nep.log[1].pad == "/api/manager/devices/device/" && nep.log.size() == 10);
  for (auto &v : nep.log) assert(v.pad.find("..") == std::string::npos);
  auto ms = m.ophalen();
  assert(ms[0].cap == "inhoud" && ms[0].dev == dev::AANTAL);  // eerst de lijst, dan de standen
  assert(m.inhoud()->lampen.size() == 2 && m.inhoud()->naam == "Kamer");
  assert(zoek(ms, HANGLAMP, "dim") == "0.25" && zoek(ms, HANGLAMP, "onoff") == "true");
  assert(zoek(ms, HANGLAMP, "light_mode") == "color" && zoek(ms, HANGLAMP, "light_hue") == "null");
  assert(zoek(ms, HANGLAMP, "available") == "true" && zoek(ms, 2, "available") == "(niets)");
  assert(m.ophalen().empty());
}

static void ritme() {
  Nep nep;
  Motor m(nep.transport());
  m.actief(true);
  begin(m);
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
  Motor m(nep.transport());
  begin(m, 0xFFFFF000u);
  nep.log.clear();
  loop(m, 0xFFFFF800u);
  assert(nep.log.empty());
  loop(m, 0x00003000u);
  assert(nep.log.size() == 1);
}

static void opdrachten() {
  Nep nep;
  Motor m(nep.transport());
  begin(m);
  nep.log.clear();
  // Snel vegen: alleen de laatste stand, en opdrachten gaan voor lezen.
  m.zet(MIDDEN, "dim", "0.1", 32000);
  m.zet(MIDDEN, "onoff", "true", 32000);
  m.zet(MIDDEN, "dim", "0.2", 32050);
  m.zet(MIDDEN, "dim", "0.3", 32100);
  loop(m, 32200, 2);
  assert(nep.log.size() == 2 && nep.aantal("PUT") == 2);
  assert(nep.log[0].pad == "/api/manager/devices/device/aa-2/capability/onoff");
  assert(nep.log[1].pad == "/api/manager/devices/device/aa-2/capability/dim" && nep.log[1].body == R"({"value":0.3})");
  // Alleen lampen en thermostaat, alleen bekende onderdelen.
  nep.log.clear();
  m.zet(ROOK, "onoff", "true", 32300);
  m.zet(HANGLAMP, "target_temperature", "20", 32300);
  m.zet(THERMOSTAAT, "onoff", "false", 32300);
  m.zet(HANGLAMP, "../x", "1", 32300);
  loop(m, 32300);
  assert(nep.aantal("PUT") == 0);
  // Na een opdracht wordt de lamp na ruim 3 s teruggelezen; eerder springt de waarde terug.
  m.zet(HANGLAMP, "dim", "0.5", 33000);
  loop(m, 33000);
  nep.log.clear();
  loop(m, 35000);
  assert(nep.log.empty());
  loop(m, 36300);
  assert(nep.log.size() == 2 && nep.log[0].pad == "/api/manager/devices/device/aa-1");  // en aa-2 van daarnet
}

static void oude_opdracht() {            // na een storing gaan niet ineens lampen aan
  Nep nep;
  Motor m(nep.transport());
  begin(m);
  m.zet(HANGLAMP, "onoff", "true", 2000);
  m.mood(0, 2000);
  nep.log.clear();
  loop(m, 12500);
  assert(nep.aantal("PUT") == 0 && nep.aantal("POST") == 0);
}

static void storing() {
  Nep nep;
  Motor m(nep.transport());
  begin(m);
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
  m.zet(HANGLAMP, "onoff", "true", 228000);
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
  Motor m(nep.transport());
  begin(m);
  nep.status = 401;
  loop(m, 32000);
  assert(m.status() == Status::GEWEIGERD);
  nep.log.clear();
  m.zet(HANGLAMP, "onoff", "true", 40000);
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
  Motor m(nep.transport());
  begin(m);
  assert(m.status() == Status::GEEN_VERBINDING);
  assert(zoek(m.ophalen(), HANGLAMP, "available") == "(niets)");
}

static void opnieuw_gekoppeld() {        // apparaat opnieuw gekoppeld in Homey: nieuw ID, dus lijst opnieuw
  Nep nep;
  Motor m(nep.transport());
  begin(m);
  nep.status = 404;
  loop(m, 32000, 1);
  nep.status = 200;
  nep.log.clear();
  loop(m, 93000);
  bool gezocht = false;
  for (auto &v : nep.log) gezocht |= v.pad == "/api/manager/devices/device/";
  assert(gezocht && m.status() == Status::OK);
}

static void moods_en_flows() {
  Nep nep;
  Motor m(nep.transport());
  begin(m);
  nep.log.clear();
  m.mood(0, 1500);
  loop(m, 1500);
  assert(nep.log.size() == 1 && nep.log[0].methode == std::string("POST"));
  assert(nep.log[0].pad == "/api/manager/moods/mood/bb-1/set");
  nep.log.clear();
  m.ophalen();
  m.flow(dev::SLAAP, 1600);              // een geavanceerde flow heeft een ander adres dan een gewone
  m.flow(0, 1600); m.flow(0, 1600);      // twee keer tikken is twee keer starten
  m.mood(1, 1600); m.mood(9, 1600); m.mood(-1, 1600); m.flow(1, 1600); m.flow(-1, 1600);  // bestaan niet
  loop(m, 1600);
  assert(nep.log.size() == 3 && nep.log[0].pad == "/api/manager/flow/advancedflow/cc-1/trigger");
  assert(nep.log[1].pad == "/api/manager/flow/flow/dd-1/trigger" && nep.log[2].pad == nep.log[1].pad);
  assert(zoek(m.ophalen(), dev::AANTAL, "mislukt") == "(niets)");
}

// Een andere ruimte kiezen: nummers horen bij de lijst die op het scherm staat, nooit bij de volgende
static void andere_ruimte() {
  Nep nep;
  Motor m(nep.transport());
  loop(m, 1000);                         // nog niets gekozen: wel ruimtes en rookmelder, geen lampen
  auto i = m.inhoud();
  assert(i->id.empty() && i->ruimtes.size() == 2 && i->lampen.empty() && i->rook.size() == 1);
  assert(zoek(m.ophalen(), ROOK, "available") == "true");
  m.ruimte("z1");
  loop(m, 2000);
  m.zet(HANGLAMP, "onoff", "true", 2000);  // het scherm heeft de nieuwe lijst nog niet: niets doen
  nep.log.clear();
  loop(m, 2000);
  assert(nep.aantal("PUT") == 0 && m.ophalen()[0].cap == "inhoud" && m.inhoud()->lampen.size() == 2);
  m.zet(HANGLAMP, "onoff", "true", 3000);
  m.ruimte("z2");                        // een tik van net ervoor blijft voor die lamp
  loop(m, 3000);
  assert(nep.aantal("PUT") == 1 && m.inhoud()->lampen.empty() && m.inhoud()->naam == "Zolder");
  bool goed = false;
  for (auto &v : nep.log) goed |= v.pad == "/api/manager/devices/device/aa-1/capability/onoff";
  assert(goed);
  // Opnieuw zoeken: niet te vaak, en zonder verandering merkt het scherm er niets van
  m.ophalen(); nep.log.clear();
  m.zoek(); loop(m, 4000);
  assert(nep.log.empty());
  loop(m, 19000);
  auto ms = m.ophalen();
  assert(nep.log.size() >= 6 && zoek(ms, dev::AANTAL, "inhoud") == "(niets)");
  nep.lijst.replace(nep.lijst.find("Rookmelder"), 10, "Rook hal"); m.zoek(); loop(m, 40000);
  assert(zoek(m.ophalen(), dev::AANTAL, "inhoud") == "" && m.inhoud()->rook[0].naam == "Rook hal");
}

// De sleutel mag de ruimtes niet lezen: dat is geen storing, de rest werkt door
static void zonder_recht() {
  Nep nep;
  nep.zonecode = 403;
  Motor m(nep.transport());
  begin(m);
  assert(m.status() == Status::OK && !m.inhoud()->recht && m.inhoud()->rook.size() == 1);
  nep.zonecode = 200;
  m.nieuwe_sleutel();
  loop(m, 2000);
  assert(m.inhoud()->recht && m.inhoud()->lampen.size() == 2);
  // Een ingetrokken sleutel is wel een weigering; een fout bij Homey geen reden om alles leeg te halen
  nep.zonecode = 401; m.nieuwe_sleutel(); loop(m, 3000);
  assert(m.status() == Status::GEWEIGERD && m.inhoud()->lampen.size() == 2);
  nep.zonecode = 500; m.nieuwe_sleutel(); loop(m, 64000);
  assert(m.status() == Status::OK && m.inhoud()->lampen.size() == 2);
  nep.zonecode = 200; loop(m, 70000);
  assert(m.inhoud()->recht && m.inhoud()->lampen.size() == 2);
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
  std::string lijst = R"({"a1":{"id":"a1","class":"camera","name":"Kamer","zone":"z1"},"a2":{"id":"a2","name":"Kamer","zone":"z1","class":"speaker","capabilitiesObj":{"speaker_playing":{"value":false}}},)"
                      R"("a3":{"id":"a3","name":"Hanglamp","zone":"z1","class":"light","capabilitiesObj":{"onoff":{"value":true}}}})";
  std::string weer = R"({"state":"Lichte regen","temperature":11.1,"iconId":"rain_light_night","screensaver":{"frames":[1,[2,3]]},)"
                     R"("forecastHourly":[{"time":1798135200,"temperature":10.4,"iconId":"x"},{"time":1798138800,"temperature":9}],)"
                     R"("forecast":[{"time":1798196400,"temperatureMin":5.2,"temperatureMax":8.5}]})";
  int weercode = 200;
  Motor m([&](const Verzoek &v, const Ontvanger &uit) {
    nep.log.push_back(v);
    const bool w = v.pad == "/api/manager/weather/weather";
    if (w && weercode != 200) return weercode;
    const std::string a = w ? weer : v.pad == "/api/manager/devices/device/" ? lijst : v.pad == "/api/manager/zones/zone/" ? ZONES : v.pad.size() < 40 && v.pad.back() == '/' ? "{}" : nep.apparaat;
    uit(a.data(), a.size());
    return 200;
  });
  begin(m);
  auto ms = m.ophalen();
  assert(nep.log.size() == 9 && nep.log[7].pad == "/api/manager/devices/device/a2");
  assert(zoek(ms, WEER, "temperature") == "11.1" && zoek(ms, WEER, "state") == "Lichte regen");
  assert(zoek(ms, WEER, "uur0.temperature") == "10.4" && zoek(ms, WEER, "uur1.time") == "1798138800");
  assert(zoek(ms, WEER, "dag0.temperatureMin") == "5.2" && zoek(ms, WEER, "dag0.time") == "1798196400");
  // Weer is bijzaak: een storing daar is geen storing van Homey, en wordt niet meteen herhaald
  weercode = 500;
  nep.log.clear();
  loop(m, 902000);
  int keer = 0;
  for (auto &v : nep.log) keer += v.pad == "/api/manager/weather/weather";
  assert(keer == 1 && m.status() == Status::OK && zoek(m.ophalen(), WEER, "available") == "false");
  nep.log.clear();
  m.zet(MUZIEK, "volume_set", "0.2", 903000);
  m.zet(MUZIEK, "onoff", "true", 903000);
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
  Motor *mp = nullptr;
  bool tik_tijdens = false;
  Motor m([&](const Verzoek &v, const Ontvanger &uit) {
    log.push_back(v.methode + (" " + v.pad));
    const std::string a = v.pad == "/api/manager/devices/device/" ? R"({"a2":{"id":"a2","name":"Kamer","zone":"z1","class":"speaker","capabilitiesObj":{"speaker_playing":{"value":false}}}})"
                          : v.pad == "/api/manager/zones/zone/" ? ZONES
                          : v.pad.back() == '/' ? "{}"
                          : v.pad == "/api/manager/weather/weather" ? "{}"
                          : R"({"available":true,"images":[{"id":"q","imageObj":{"id":"ab","url":")" + plaatje + R"("}},{"imageObj":{"url":"/api/image/tweede"}}],)"
                            R"("capabilitiesObj":{"speaker_position":{"value":42,"lastUpdated":)" + tijd + R"(},"speaker_track":{"value":")" + nummer +
                            R"("},"speaker_album":{"value":"Plaat"}}})";
    uit(a.data(), a.size());
    return 200;
  }, [&](const std::string &pad, const std::function<bool()> &stop) {
    log.push_back("HOES " + pad);
    if (tik_tijdens) mp->zet(MUZIEK, "speaker_next", "true", 20000);
    return !stop() && lukt;
  });
  mp = &m;
  auto hoezen = [&] { int k = 0; for (auto &l : log) k += l.rfind("HOES", 0) == 0; return k; };
  begin(m);
  auto ms = m.ophalen();
  assert(zoek(ms, MUZIEK, "positie") == "42 1798135200123" && zoek(ms, MUZIEK, "speaker_track") == "Een");
  loop(m, 5000);
  assert(hoezen() == 0);                              // Muziek is niet open
  m.muziek_open(true);
  loop(m, 6000);
  assert(log.back() == "GET /api/manager/devices/device/a2");  // meteen verse gegevens
  loop(m, 6600);
  assert(log.back() == "HOES /api/image/ab-12" && zoek(m.ophalen(), MUZIEK, "hoes") == "nieuw");
  log.clear(); loop(m, 11100);
  assert(hoezen() == 0 && log.size() == 1);           // open: elke 5 tellen lezen, hoes niet opnieuw
  nummer = "Twee"; loop(m, 16200);
  assert(zoek(m.ophalen(), MUZIEK, "hoes") == "weg");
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
  assert(zoek(m.ophalen(), MUZIEK, "hoes") == "weg");
  m.muziek_open(true); log.clear(); loop(m, 61000); loop(m, 62000);
  assert(hoezen() == 1 && zoek(m.ophalen(), MUZIEK, "hoes") == "nieuw");
  // Alleen plaatjes van Homey zelf
  for (const char *fout : {"http://ergens/x", "/api/image/../x", "/api/image/", "//kwaad/api/image/x"}) {
    plaatje = fout; nummer += "!"; log.clear();
    loop(m, 70000); loop(m, 80000); m.muziek_open(false); loop(m, 80001); m.muziek_open(true); loop(m, 80002); loop(m, 81000);
    assert(hoezen() == 0);
  }
}

// Zonwering: na een opdracht een minuut lang vaker kijken, want hij is onderweg. Een thermostaat vertelt wat hij kan.
static void zonwering_en_standen() {
  std::vector<Verzoek> log;
  Motor m([&](const Verzoek &v, const Ontvanger &uit) {
    if (v.pad != "/api/manager/weather/weather") log.push_back(v);
    const std::string a =
        v.pad == "/api/manager/devices/device/" ? R"({"g1":{"id":"g1","name":"Gordijn","zone":"z1","class":"blinds","capabilitiesObj":{"windowcoverings_set":{"value":1}}},)"
                                                  R"("t1":{"id":"t1","name":"Airco","zone":"z1","class":"thermostat","capabilitiesObj":{"target_temperature":{"value":20},"thermostat_mode":{"value":"cool"}}}})"
        : v.pad == "/api/manager/zones/zone/" ? ZONES
        : v.pad.back() == '/' ? "{}"
        : v.pad == "/api/manager/devices/device/t1" ? R"({"available":true,"capabilitiesObj":{"target_temperature":{"value":20,"min":16,"max":30,"step":1},)"
                                                      R"("thermostat_mode":{"value":"cool","values":[{"id":"off","title":{"nl":"Uit"}},{"id":"cool","title":"x"},{"id":"auto"}]},"iets":{"values":[{"id":"fout"}]}}})"
        : R"({"available":true,"capabilitiesObj":{"windowcoverings_set":{"value":0.4}}})";
    uit(a.data(), a.size());
    return 200;
  });
  begin(m);
  auto ms = m.ophalen();
  assert(zoek(ms, dev::ZON, "windowcoverings_set") == "0.4");
  assert(zoek(ms, THERMOSTAAT, "target_temperature.min") == "16" && zoek(ms, THERMOSTAAT, "target_temperature.max") == "30");
  assert(zoek(ms, THERMOSTAAT, "target_temperature.step") == "1" && zoek(ms, THERMOSTAAT, "target_temperature") == "20");
  assert(zoek(ms, THERMOSTAAT, "thermostat_mode.values") == "off,cool,auto," && zoek(ms, THERMOSTAAT, "thermostat_mode") == "cool");
  auto keer = [&](uint32_t van, uint32_t tot) {
    log.clear();
    for (uint32_t t = van; t <= tot; t += 500) loop(m, t);
    int n = 0;
    for (auto &v : log) n += v.methode == std::string("GET") && v.pad == "/api/manager/devices/device/g1";
    return n;
  };
  assert(keer(1500, 30500) == 0);
  m.zet(dev::ZON, "onoff", "true", 40000);
  m.zet(dev::ZON, "windowcoverings_set", "0.00", 40000);
  log.clear(); loop(m, 40000);
  assert(log[0].pad == "/api/manager/devices/device/g1/capability/windowcoverings_set" && log[0].methode == std::string("PUT"));
  for (auto &v : log) assert(v.pad.find("onoff") == std::string::npos);
  assert(keer(40500, 99500) >= 10);
  assert(keer(100000, 128000) <= 1);
}

int main() {
  zonwering_en_standen();
  hoes();
  lezen(); ritme(); ritme_over_nul(); opdrachten(); oude_opdracht(); storing(); geweigerd();
  half_antwoord(); opnieuw_gekoppeld(); moods_en_flows(); andere_ruimte(); zonder_recht(); lange_tekst(); soort_en_weer();
  puts("homey: alle tests geslaagd");
}
