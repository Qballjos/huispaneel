#include "../components/homey/live.h"
#include "../components/homey/motor.h"

#undef NDEBUG
#include <cassert>
#include <cstdio>

using namespace esphome::homey;
using Fase = Live::Fase;

struct Proef {
  std::vector<std::string> weg, binnen;
  Live live{[this](const std::string &s) { weg.push_back(s); },
            [this](const std::string &i, const std::string &c, const std::string &w) { binnen.push_back(i + "|" + c + "|" + w); }};
  // In stukjes, zoals het van het netwerk komt
  void in(const std::string &s, uint32_t nu = 1000, size_t stuk = 5) {
    for (size_t i = 0; i < s.size(); i += stuk) live.voer(s.data() + i, std::min(stuk, s.size() - i), i + stuk >= s.size(), nu);
  }
  void klaar() {
    live.begin("a:b-c", {"aa-1", "aa-2", "aa-3"}, 1000);
    in(R"(0{"sid":"x","upgrades":[],"pingInterval":60000,"pingTimeout":55000})");
    in("40");
    in(R"(430[null,{"namespace":"/api","success":true}])");
    in("40/api,");
    for (int i = 0; i < 3; i++) in("43/api," + std::to_string(i) + "[null]");
  }
};

static void aanmelden() {
  for (size_t stuk : {1, 3, 500}) {
    Proef p;
    p.live.begin("a:b-c", {"aa-1", "aa-2"}, 1000);
    p.in(R"(0{"sid":"x"})", 1000, stuk);
    assert(p.weg.empty());
    p.in("40", 1000, stuk);
    assert(p.weg.back() == R"(420["handshakeClient",{"token":"a:b-c"}])");
    p.in(R"(430[null,{"namespace":"/api"}])", 1000, stuk);
    assert(p.weg.back() == "40/api," && p.live.fase() == Fase::NAAMRUIMTE);
    p.in("40/api", 1000, stuk);
    assert(p.weg.back() == R"(42/api,0["subscribe","homey:device:aa-1"])");
    assert(p.binnen.empty());
    p.in("43/api,0[null]", 1000, stuk);
    assert(p.binnen.back() == "aa-1||" && p.weg.back() == R"(42/api,1["subscribe","homey:device:aa-2"])");
    // Een leeg antwoord is ook goed; een fout slaat alleen dit apparaat over
    p.in(R"(43/api,1[{"error":"Missing Scopes"}])", 1000, stuk);
    assert(p.binnen.size() == 1 && p.live.fase() == Fase::KLAAR && p.weg.size() == 4);
  }
}

static void geweigerd() {
  Proef p;
  p.live.begin("oud", {"aa-1"}, 1000);
  p.in("40");
  p.in(R"(430[{"error":"Session Not Found","stack":"Error: [x] {y}"}])");
  assert(p.live.fase() == Fase::GEWEIGERD && p.weg.size() == 1);
  p.live.begin("a\"b", {"aa-1"}, 1000);
  assert(p.live.fase() == Fase::GEWEIGERD);
  // Een vreemde naamruimte sturen we niet terug
  p.live.begin("goed", {"aa-1"}, 1000);
  p.in("40");
  p.in(R"(430[null,{"namespace":"/a,b"}])");
  assert(p.live.fase() == Fase::GEWEIGERD);
}

static void waarden() {
  Proef p;
  p.klaar();
  p.binnen.clear();
  p.in(R"(42/api,["homey:device:aa-1","capability",{"capabilityId":"dim","value":0.5,"transactionId":"t"}])");
  p.in(R"(42/api,["homey:device:aa-2","capability",{"value":false,"capabilityId":"onoff"}])");
  p.in(R"(42/api,["homey:device:aa-2","capability",{"value":null,"capabilityId":"measure_battery"}])");
  p.in(R"(42/api,["homey:device:aa-3","capability",{"value":"[\"heat\"]","capabilityId":"thermostat_mode"}])");
  p.in(R"(42/api,["homey:device:aa-3","update",{"name":"x","available":false,"capabilitiesObj":{"dim":{"value":1,"available":true}}}])");
  assert((p.binnen == std::vector<std::string>{"aa-1|dim|0.5", "aa-2|onoff|false", "aa-2|measure_battery|null", "aa-3|thermostat_mode|[\"heat\"]", "aa-3|available|false"}));
  // Wat we niet kennen laten we liggen
  const size_t n = p.binnen.size();
  p.in(R"(42/api,["homey:manager:devices","capability",{"value":1,"capabilityId":"dim"}])");
  p.in(R"(42/anders,["homey:device:aa-1","capability",{"value":1,"capabilityId":"dim"}])");
  p.in(R"(42/api,["homey:device:aa-1","capability",{"capabilityId":"dim"}])");
  p.in(R"(42/api,["homey:device:aa-1","delete"])");
  p.in(R"(42/api,["homey:device:aa-1","update",{"name":"y"}])");
  p.in(std::string("42/api,[\"homey:device:aa-1\",\"update\",{\"icon\":\"") + std::string(20000, 'x') + "\"}]");
  assert(p.binnen.size() == n && p.live.fase() == Fase::KLAAR);
}

static void wakker_blijven() {
  Proef p;
  p.klaar();
  const size_t n = p.weg.size();
  p.live.tik(20000);
  assert(p.weg.size() == n);
  p.live.tik(26000);
  assert(p.weg.back() == "2" && p.weg.size() == n + 1);
  p.in("3", 26100);
  p.live.tik(86000);
  assert(p.live.fase() == Fase::KLAAR);
  p.live.tik(86200);
  assert(p.live.fase() == Fase::WEG);  // een minuut niets gehoord
  Proef q;
  q.live.begin("a", {"aa-1"}, 0xFFFFFF00u);  // millis() loopt over
  q.live.tik(0x00000100u);
  assert(q.live.fase() == Fase::OPENEN);
  q.live.tik(11000);
  assert(q.live.fase() == Fase::WEG);  // geen antwoord op het aanmelden
  for (const char *einde : {"41", "41/api,", R"(44/api,"stuk")", "1"}) {
    Proef r;
    r.klaar();
    r.in(einde);
    assert(r.live.fase() == Fase::WEG);
  }
}

// De motor vraagt minder als berichten vanzelf komen, en weer gewoon als dat ophoudt
static void met_motor() {
  std::vector<std::string> log;
  Motor m([&](const Verzoek &v, const Ontvanger &uit) {
    const std::string a =
        v.pad == "/api/manager/devices/device/"
            ? R"({"l1":{"name":"Lamp","zone":"z1","class":"light","capabilitiesObj":{"onoff":{"value":true}}},)"
              R"("r1":{"name":"Rook","zone":"z1","class":"sensor","capabilitiesObj":{"alarm_smoke":{"value":false}}},)"
              R"("c1":{"name":"Deur","zone":"z1","class":"sensor","capabilitiesObj":{"alarm_contact":{"value":false}}}})"
        : v.pad == "/api/manager/zones/zone/" ? R"({"z1":{"name":"Kamer","parent":null}})"
        : v.pad.back() == '/'                 ? "{}"
                                              : R"({"available":true,"capabilitiesObj":{"onoff":{"value":true}}})";
    if (v.pad.find("weather") == std::string::npos) log.push_back(v.pad.substr(v.pad.rfind('/') + 1));
    uit(a.data(), a.size());
    return 200;
  });
  auto draai = [&](uint32_t nu) {
    log.clear();
    for (int i = 0; i < 60 && m.stap(nu); i++) {}
    return log;
  };
  using L = std::vector<std::string>;
  m.ruimte("z1");
  assert(m.live_ids().empty());
  draai(1000);
  m.inhoud();
  m.ophalen();
  assert((m.live_ids() == L{"l1", "r1", "c1"}) && m.live_lijst() == 1);
  for (auto &id : m.live_ids()) m.live(id, "", "", 2000);
  assert(m.ophalen().empty());
  assert((draai(2000) == L{"l1", "r1", "c1"}));  // na het abonneren een keer alles
  m.ophalen();
  m.live("c1", "alarm_contact", "true", 2100);
  m.live("onbekend", "onoff", "true", 2100);
  auto ms = m.ophalen();
  assert(ms.size() == 1 && ms[0].dev == dev::CONTACT && ms[0].cap == "alarm_contact" && ms[0].waarde == "true");
  assert(draai(31000).empty());
  assert((draai(32100) == L{"r1"}));  // rookmelders blijven we zelf controleren
  // Een opdracht lezen we nog steeds terug
  m.zet(dev::LAMP, "onoff", "false", 33000);
  assert((draai(33000) == L{"onoff"}) && (draai(36300) == L{"l1"}));
  // Verbinding weg: meteen weer zelf vragen
  m.live_weg();
  assert((draai(66400) == L{"l1", "r1", "c1"}));
}

int main() {
  aanmelden(); geweigerd(); waarden(); wakker_blijven(); met_motor();
  puts("live: alle tests geslaagd");
}
