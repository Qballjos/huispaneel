#include "../components/homey/zoeker.h"

#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <map>

using namespace esphome::homey;

// Een verzonnen huis. Bewust andere namen, merken en een andere indeling dan bij de maker.
static std::map<std::string, std::string> huis() {
  return {
      {"zones/zone/", R"({"h":{"id":"h","name":"Home","parent":null},"b":{"id":"b","name":"Downstairs","parent":"h"},)"
                      R"("l":{"id":"l","name":"Lounge","parent":"b"},"n":{"id":"n","name":"Reading nook","parent":"l"},)"
                      R"("k":{"id":"k","name":"Küche","parent":"b"},"s":{"id":"s","name":"Studio","parent":"h"}})"},
      {"devices/device/",
       R"({"l1":{"id":"l1","name":"Zebra","zone":"l","class":"light","virtualClass":null,"capabilities":["onoff"],"capabilitiesObj":{"onoff":{"id":"onoff","value":true},"dim":{"value":1},"light_hue":{"value":0},"light_mode":{"value":"color"}}},)"
       R"("l2":{"id":"l2","name":"Aap ","zone":"n","class":"socket","virtualClass":"light","capabilitiesObj":{"onoff":{"value":true}}},)"
       R"("x1":{"id":"x1","name":"Server","zone":"l","class":"socket","virtualClass":null,"capabilitiesObj":{"onoff":{"value":true}}},)"
       R"("x2":{"id":"x2","name":"Kookplaat lamp","zone":"k","class":"light","capabilitiesObj":{"onoff":{"value":true}}},)"
       R"("t0":{"id":"t0","name":"Radiator","zone":"l","class":"heater","capabilitiesObj":{"target_temperature":{"value":20}}},)"
       R"("t1":{"id":"t1","name":"Tado","zone":"l","class":"thermostat","capabilitiesObj":{"target_temperature":{"value":20},"thermostat_mode":{"value":"heat"}}},)"
       R"("t2":{"id":"t2","name":"Klimaatsensor","zone":"l","class":"sensor","capabilitiesObj":{"measure_temperature":{"value":20}}},)"
       R"("z1":{"id":"z1","name":"Roller left","zone":"l","class":"blinds","capabilitiesObj":{"windowcoverings_set":{"value":1}}},)"
       R"("z2":{"id":"z2","name":"Awning","zone":"l","class":"sunshade","capabilitiesObj":{"windowcoverings_state":{"value":"up"}}},)"
       R"("z3":{"id":"z3","name":"Curtain","zone":"n","class":"socket","capabilitiesObj":{"onoff":{"value":true},"windowcoverings_set":{"value":1},"windowcoverings_state":{"value":"up"}}},)"
       R"("z4":{"id":"z4","name":"Garage","zone":"l","class":"garagedoor","capabilitiesObj":{"windowcoverings_closed":{"value":true}}},)"
       R"("z5":{"id":"z5","name":"Kitchen blind","zone":"k","class":"blinds","capabilitiesObj":{"windowcoverings_set":{"value":1}}},)"
       R"("m1":{"id":"m1","name":"Tv","zone":"l","class":"tv","capabilitiesObj":{"speaker_playing":{"value":true}}},)"
       R"("m2":{"id":"m2","name":"Boom","zone":"l","class":"speaker","capabilitiesObj":{"speaker_playing":{"value":true}}},)"
       R"("m3":{"id":"m3","name":"lounge","zone":"l","class":"speaker","capabilitiesObj":{"speaker_playing":{"value":true}}},)"
       R"("c1":{"id":"c1","name":"Front door sensor","zone":"s","class":"sensor","capabilitiesObj":{"alarm_contact":{"value":false}}},)"
       R"("c2":{"id":"c2","name":"Dishwasher","zone":"k","class":"other","capabilitiesObj":{"alarm_contact":{"value":false}}},)"
       R"("r1":{"id":"r1","name":"Smoke hall","zone":"h","class":"sensor","capabilitiesObj":{"alarm_smoke":{"value":false}}},)"
       R"("k1":{"id":"k1","name":"Dimmer switch","zone":"l","class":"remote","capabilitiesObj":{"measure_battery":{"value":1}}},)"
       R"("k2":{"id":"k2","name":"Doorbell","zone":"s","class":"button","capabilitiesObj":{"button":{"value":true}}},)"
       R"("../kwaad":{"id":"q","name":"Kwaad","zone":"l","class":"light","capabilitiesObj":{"onoff":{"value":true}}}})"},
      {"moods/mood/", R"({"m1":{"id":"m1","name":"Downstairs - Dinner","zone":"b","preset":null,"devices":{"l1":{"name":"x"}}},"m2":{"id":"m2","name":"Studio","zone":"s"},"m3":{"id":"m3","name":"All off","zone":"h"}})"},
      {"flow/flowfolder/", R"({"f1":{"id":"f1","name":"LOUNGE","parent":null},"f2":{"id":"f2","name":"Lighting","parent":"f1"},"f3":{"id":"f3","name":"Kitchen","parent":null}})"},
      {"flow/flow/",
       R"({"a1":{"id":"a1","name":"SF | Lamps on -> All on","folder":"f2","enabled":true,"broken":false,"trigger":{"id":"homey:device:k1:pressed","args":{"action":"press"}},"conditions":[],"actions":[{"id":"homey:device:l1:on"}]},)"
       R"("a2":{"id":"a2","name":"Dim","folder":"f2","enabled":true,"trigger":{"id":"homey:device:k1:pressed","args":{"action":"up-hold"}},"actions":[]},)"
       R"("a3":{"id":"a3","name":"Someone home","folder":"f1","enabled":true,"trigger":{"id":"homey:manager:presence:first_user_enter"},"actions":[{"id":"homey:device:l1:on"}]},)"
       R"("a4":{"id":"a4","name":"Off","folder":"f1","enabled":false,"trigger":{"id":"homey:manager:flow:programmatic_trigger"},"actions":[]},)"
       R"("a5":{"id":"a5","name":"Bell lights lounge","folder":"f3","enabled":true,"trigger":{"id":"homey:device:k2:pressed"},"actions":[{"id":"homey:manager:logic:x"},{"id":"homey:device:l2:on"}]},)"
       R"("a7":{"id":"a7","name":"Battery low","folder":"f1","enabled":true,"trigger":{"id":"homey:device:k1:measure_battery_threshold_below"},"actions":[]},)"
       R"("a6":{"id":"a6","name":"Studio only","folder":"f3","enabled":true,"trigger":{"id":"homey:device:k2:pressed"},"actions":[{"id":"homey:device:x9:on"}]}})"},
      {"flow/advancedflow/",
       R"({"v1":{"id":"v1","name":"Good night everyone","folder":null,"enabled":true,"cards":{"c1":{"type":"start","x":1},"c2":{"id":"homey:device:l1:off","type":"action"}}},)"
       R"("v2":{"id":"v2","name":"Party","folder":"f1","enabled":true,"cards":{"c1":{"id":"homey:manager:flow:programmatic_trigger","type":"trigger"}}},)"
       R"("v3":{"id":"v3","name":"Night check","folder":"f1","enabled":true,"cards":{"c1":{"type":"trigger","id":"homey:manager:cron:every_nth"}}}})"}};
}

static Inhoud zoek(std::map<std::string, std::string> h, const std::string &ruimte, size_t stuk = 5) {
  Zoeker z(ruimte);
  while (z.fase() != Zoeker::KLAAR) {
    auto a = h.find(z.pad());
    bool goed = a != h.end();
    if (goed) {
      Lezer &l = z.begin();
      for (size_t i = 0; i < a->second.size(); i += stuk) l.voer(a->second.data() + i, std::min(stuk, a->second.size() - i));
      goed = l.klaar();
      assert(goed);
    }
    z.klaar(goed);
  }
  return z.inhoud();
}
static std::string namen(const std::vector<Ding> &l) {
  std::string s;
  for (auto &d : l) s += d.naam + (d.standaard ? "" : "(uit)") + ",";
  return s;
}

int main() {
  {
    const auto i = zoek(huis(), "l");
    assert(i.naam == "Lounge" && i.recht);
    assert(namen(i.lampen) == "Aap,Zebra,");  // ook in de leeshoek; niet de server, niet de keuken, geen vreemd ID
    assert(i.lampen[0].kan == 0 && i.lampen[1].kan == (Ding::DIM | Ding::KLEUR | Ding::MODUS));
    assert(i.thermostaat.id == "t1" && i.thermostaat.kan == Ding::STAND && i.thermometer.id == "t2");
    // Alleen van deze ruimte. Een zonnescherm pas na een vinkje, een garagedeur nooit.
    assert(namen(i.zonwering) == "Curtain,Roller left,Awning(uit)," && i.zonwering[0].kan == (Ding::POSITIE | Ding::RICHTING));
    assert(i.zonwering[1].kan == Ding::POSITIE && i.zonwering[2].kan == Ding::RICHTING);
    assert(i.speaker.id == "m3");             // heet net als de ruimte
    assert(namen(i.contacten) == "Front door," && namen(i.rook) == "Smoke hall,");
    assert(namen(i.moods) == "Dinner,");      // eigen moods zijn er niet: die van het gebied erboven
    assert(namen(i.flows) == "Bell lights lounge,Lamps on,Party,Dim(uit),");
    assert(i.flows[2].kan == Ding::GEAVANCEERD && i.slaap.id == "v1" && i.slaap.kan == Ding::GEAVANCEERD);
    std::string boom;
    for (auto &r : i.ruimtes) boom += std::string(r.diep, '-') + r.naam + " ";
    assert(boom == "Home -Downstairs --Küche --Lounge ---Reading nook -Studio ");
    assert(zoek(huis(), "l", 100000) == i && zoek(huis(), "l", 1) == i);
  }
  {  // Een heel gebied kiezen mag ook
    const auto i = zoek(huis(), "h");
    assert(i.lampen.size() == 3 && namen(i.moods) == "All off,Dinner,Studio,");
  }
  {  // Kale kamer: geen thermostaat, geen lampen, geen flows. Deuren en rook blijven.
    const auto i = zoek(huis(), "s");
    assert(i.lampen.empty() && !i.thermostaat && !i.speaker && i.contacten.size() == 1 && i.rook.size() == 1);
    assert(namen(i.moods) == "Studio,");
  }
  {  // Nog niets gekozen, of de ruimte bestaat niet meer
    for (const char *r : {"", "weg"}) {
      const auto i = zoek(huis(), r);
      assert(i.id.empty() && i.ruimtes.size() == 6 && i.lampen.empty() && i.flows.empty() && i.rook.size() == 1);
    }
  }
  {  // Sleutel zonder recht op ruimtes, of zonder flows
    auto h = huis();
    h.erase("zones/zone/");
    auto i = zoek(h, "l");
    assert(!i.recht && i.id.empty() && i.contacten.size() == 1);
    h = huis();
    h.erase("flow/flow/"); h.erase("flow/advancedflow/"); h.erase("flow/flowfolder/"); h.erase("moods/mood/");
    i = zoek(h, "l");
    assert(i.recht && i.lampen.size() == 2 && i.flows.empty() && i.moods.empty() && !i.slaap);
  }
  {  // Een kring in de ruimtes, en veel te veel lampen
    auto h = huis();
    h["zones/zone/"] = R"({"a":{"name":"A","parent":"b"},"b":{"name":"B","parent":"a"}})";
    std::string d = "{";
    for (int k = 0; k < 300; k++)
      d += (k ? "," : "") + std::string("\"d") + std::to_string(k) + R"(":{"name":"Lamp","zone":"a","class":"light","capabilitiesObj":{"onoff":{"value":true}}})";
    h["devices/device/"] = d + "}";
    const auto i = zoek(h, "a");
    assert(i.ruimtes.size() == 2 && i.lampen.size() == (size_t) dev::N_LAMPEN);
  }
  {  // Meer deuren en melders dan er passen: dat blijft bekend
    auto h = huis();
    std::string d = "{";
    for (int k = 0; k < 40; k++)
      d += (k ? "," : "") + std::string("\"d") + std::to_string(k) + R"(":{"name":"Raam","zone":"a","class":"sensor","capabilitiesObj":{"alarm_contact":{"value":true},"alarm_smoke":{"value":false}}})";
    h["devices/device/"] = d + "}";
    const auto i = zoek(h, "l");
    assert(i.contacten.size() == (size_t) dev::N_CONTACTEN && i.meer_contacten == 40 - dev::N_CONTACTEN && i.meer_rook == 40 - dev::N_ROOK);
    assert(zoek(huis(), "l").meer_contacten == 0 && zoek(huis(), "l").meer_rook == 0);
  }
  {  // Afgebroken antwoord: dezelfde fase opnieuw geeft geen dubbele
    Zoeker z("l");
    auto h = huis();
    while (z.fase() != Zoeker::KLAAR) {
      const std::string &a = h[z.pad()];
      Lezer &half = z.begin();
      half.voer(a.data(), a.size() / 2);
      assert(!half.klaar());
      Lezer &heel = z.begin();
      heel.voer(a.data(), a.size());
      z.klaar(heel.klaar());
    }
    assert(z.inhoud() == zoek(huis(), "l"));
  }
  assert(flownaam("SF | Aan -> Alles aan") == "Aan" && flownaam("-> x") == "-> x" && flownaam("Avond - zacht") == "Avond - zacht" && flownaam("Aan → x") == "Aan");
  assert(moodnaam("A & b · Eten") == "Eten" && moodnaam("Film / serie") == "Film / serie" && moodnaam(" - ") == "-");
  assert(deurnaam("Voordeur sensor") == "Voordeur" && deurnaam("Sensor") == "Sensor" && deurnaam("Achterdeur Contact Sensor") == "Achterdeur");
  assert(meldernaam("Rookmelder zolder") == "Zolder" && meldernaam("Hal Rookmelder ") == "Hal" && meldernaam("Rookmelder") == "Rookmelder" && meldernaam("Keuken") == "Keuken" && meldernaam("Rookmelder 1") == "Rookmelder 1" && meldernaam("Rookmelders gang") == "Rookmelders gang");
  puts("zoeker: alle tests geslaagd");
}
