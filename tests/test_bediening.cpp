#include "../components/paneel/bediening.h"

#undef NDEBUG
#include <cassert>
#include <cstdio>

using namespace paneel;

using esphome::homey::kenmerk;
constexpr int THERMOSTAAT = dev::THERMOSTAAT, MUZIEK = dev::MUZIEK, WEER = dev::WEER, ROOK = dev::ROOK;

// Zes lampen die elk iets anders kunnen, vijf flows en een Nest-thermostaat
static Inhoud ruimte() {
  constexpr uint8_t D = Ding::DIM, K = Ding::KLEUR | Ding::MODUS, W = Ding::WIT;
  Inhoud i;
  i.id = "z1"; i.naam = "Kamer";
  i.ruimtes = {{"h", "Huis", 0}, {"z1", "Kamer", 1}, {"z2", "Zolder", 1}};
  i.lampen = {{"l0", "Hanglamp", (uint8_t) (D | W)}, {"l1", "Kamer midden", (uint8_t) (D | K | W)}, {"l2", "Kamer links", (uint8_t) (D | K | W)},
              {"l3", "Tv-meubel lamp", D}, {"l4", "Tv-meubel strip", (uint8_t) (D | K | W)}, {"l5", "Schilderij", (uint8_t) (D | K | W)}};
  i.moods = {{"m0", "Een"}, {"m1", "Twee"}, {"m2", "Drie"}, {"m3", "Vier"}, {"m4", "Vijf"}, {"m5", "Zes"}, {"m6", "Zeven"}};
  i.flows = {{"f0", "Aan"}, {"f1", "Feller"}, {"f2", "Zachter"}, {"f3", "Uit"}, {"f4", "Ochtend"}, {"f5", "Feest"}, {"f6", "Vasthouden", 0, false}};
  i.contacten = {{"c0", "Voordeur"}, {"c1", "Achterdeur"}};
  i.rook = {{"r0", "Rook hal"}, {"r1", "Rook zolder"}};
  i.thermostaat = {"t", "Thermostaat", Ding::NEST};
  i.speaker = {"s", "Speaker"};
  i.slaap = {"g", "Welterusten"};
  return i;
}
static void zet(Bediening &b, const Inhoud &i, std::vector<uint32_t> v = {}) { b.zet_inhoud(std::make_shared<const Inhoud>(i), v); }

static Bediening huis_klaar() {
  Bediening b;
  zet(b, ruimte());
  for (int i = 0; i < 6; i++) {
    b.uit_homey(i, "available", "true", 0);
    b.uit_homey(i, "onoff", i < 2 ? "true" : "false", 0);
    b.uit_homey(i, "dim", i == 0 ? "0.4" : "0.6", 0);
    b.uit_homey(i, "light_hue", "0.25", 0);
    b.uit_homey(i, "light_saturation", "0.5", 0);
    b.uit_homey(i, "light_temperature", "0.5", 0);
  }
  b.uit_homey(THERMOSTAAT, "available", "true", 0);
  b.uit_homey(THERMOSTAAT, "target_temperature", "17", 0);
  b.uit_homey(THERMOSTAAT, "measure_temperature", "17.3", 0);
  b.uit_homey(THERMOSTAAT, "nest_thermostat_mode", "heat", 0);
  b.uit_homey(THERMOSTAAT, "nest_thermostat_eco", "false", 0);
  return b;
}
static void tik(Bediening &b, int x, int y, uint32_t nu) { b.neer(x, y); b.los(nu); }
static void veeg(Bediening &b, int x0, int y0, int x1, int y1, uint32_t nu) {
  b.neer(x0, y0);
  for (int i = 1; i <= 5; i++) b.beweeg(x0 + (x1 - x0) * i / 5, y0 + (y1 - y0) * i / 5);
  b.los(nu);
}
static std::string alles(Bediening &b) {
  std::string s;
  for (auto &o : b.ophalen())
    s += o.soort == Opdracht::ZOEK ? ""
         : o.soort == Opdracht::RUIMTE ? "ruimte:" + o.cap + " "
         : o.soort == Opdracht::VINK ? "vink:" + o.cap + " "
         : o.soort == Opdracht::OPNIEUW ? "opnieuw "
         : o.soort == Opdracht::ZET ? std::to_string(o.nr) + "." + o.cap + "=" + o.json + " "
         : o.soort == Opdracht::UPDATE ? "update "
                                  : (o.soort == Opdracht::MOOD ? "mood" : "flow") + std::to_string(o.nr) + " ";
  return s;
}

int main() {
  {  // Vegen dimt alleen lampen die aan zijn, en pas bij loslaten
    auto b = huis_klaar();
    b.open(Scherm::LAMPEN);
    assert(b.groep_dim() == 50 && b.iets_aan());
    b.neer(120, 200); b.beweeg(120, 180); b.beweeg(120, 136);  // 64 px = 0,2 scherm = 26 punten
    assert(b.sleept() && b.groep_dim() == 76 && alles(b).empty());
    b.uit_homey(0, "dim", "0.1", 100);                         // springt niet terug onder je vinger
    assert(b.groep_dim() == 76);
    b.los(200);
    assert(alles(b) == "0.dim=0.76 1.dim=0.76 " && !b.sleept() && b.groep_dim() == 76);
    b.uit_homey(0, "dim", "0.4", 1000);
    assert(b.groep_dim() == 76);
  }
  {  // Alles uit: vegen zet ze alle zes aan. Onbereikbaar doet niet mee.
    auto b = huis_klaar();
    b.open(Scherm::LAMPEN);
    tik(b, 120, 169, 10);  // aan/uit-knop
    assert(alles(b) == "0.onoff=false 1.onoff=false " && !b.iets_aan() && b.groep_dim() == 0);
    b.uit_homey(3, "available", "false", 20);
    veeg(b, 120, 250, 120, 186, 30);
    assert(alles(b) == "0.dim=0.26 0.onoff=true 1.dim=0.26 1.onoff=true 2.dim=0.26 2.onoff=true "
                       "4.dim=0.26 4.onoff=true 5.dim=0.26 5.onoff=true ");
    tik(b, 120, 169, 40);
    alles(b);
    tik(b, 120, 169, 50);
    assert(alles(b) == "0.onoff=true 1.onoff=true 2.onoff=true 4.onoff=true 5.onoff=true ");
  }
  {  // Opzij vegen bladert rond, ook als je op de knop begint; dat schakelt niets
    auto b = huis_klaar();
    b.open(Scherm::LAMPEN);
    veeg(b, 150, 169, 60, 172, 10);
    assert(b.pagina() == 1 && alles(b).empty());
    veeg(b, 30, 300, 130, 300, 20);
    veeg(b, 60, 169, 150, 169, 30);
    assert(b.pagina() == 3 && alles(b).empty());
    b.neer(100, 100); b.beweeg(104, 97); b.los(40);  // trillende vinger blijft een tik: rij 2
    assert(alles(b) == "1.onoff=false ");
    b.uit_homey(1, "available", "false", 50);
    tik(b, 100, 100, 60);
    assert(alles(b).empty());
    tik(b, 20, 20, 70);                       // pijltje linksboven
    assert(b.scherm() == Scherm::START);
  }
  {  // Kleur: bolletje slepen. Alleen lampen die aan zijn en kleur hebben.
    auto b = huis_klaar();
    b.open(Scherm::LAMPEN);
    veeg(b, 200, 250, 100, 250, 10);
    auto bol = b.bollen();
    assert(bol.size() == 1 && bol[0].lamp == 1);
    assert(bol[0].x == 182 && bol[0].y == 160);  // tint 0,25 is rechts, half verzadigd
    veeg(b, bol[0].x, bol[0].y, 120, 60, 20);
    assert(alles(b) == "1.light_mode=\"color\" 1.light_hue=0.000 1.light_saturation=0.806 ");
    assert(b.pagina() == 1);
    // Zelfde kleur: bolletjes liggen naast elkaar, zodat je ze allebei kunt pakken
    b.uit_homey(2, "onoff", "true", 5000);
    b.uit_homey(5, "onoff", "true", 5000);
    bol = b.bollen();
    assert(bol.size() == 3);
    for (size_t i = 0; i < 3; i++)
      for (size_t j = 0; j < i; j++) assert(std::hypot(bol[i].x - bol[j].x, bol[i].y - bol[j].y) >= 40);
    for (auto &p : bol) assert(p.x >= 24 && p.x <= 216 && p.y >= 24 && p.y <= 296);
  }
  {  // Wit: ook de Hanglamp, die geen light_mode kent. De Tv-meubel lamp nooit.
    auto b = huis_klaar();
    b.uit_homey(3, "onoff", "true", 0);
    b.open(Scherm::LAMPEN);
    veeg(b, 200, 250, 100, 250, 10);
    veeg(b, 200, 300, 100, 300, 20);
    auto bol = b.bollen();
    assert(b.pagina() == 2 && bol.size() == 2 && bol[0].lamp == 0 && bol[1].lamp == 1);
    veeg(b, bol[0].x, bol[0].y, bol[0].x, 240, 30);
    assert(alles(b) == "0.light_temperature=0.750 ");
    veeg(b, bol[1].x, bol[1].y, bol[1].x, 80, 40);
    assert(alles(b) == "1.light_mode=\"temperature\" 1.light_temperature=0.250 ");
  }
  {  // Thermostaat: pas een seconde na de laatste veeg versturen
    auto b = huis_klaar();
    b.open(Scherm::KLIMAAT);
    assert(b.doel_nu() == 17.0f);
    veeg(b, 120, 200, 120, 168, 1000);  // 0,1 scherm = 1,5 graad
    assert(b.doel_nu() == 18.5f && alles(b).empty());
    veeg(b, 120, 200, 120, 168, 1800);
    b.klok(2700);
    assert(b.doel_nu() == 20.0f && alles(b).empty());
    b.klok(2801);
    assert(alles(b) == "28.target_temperature=20.0 ");
    b.klok(9000);
    assert(alles(b).empty());
    // Weglopen binnen die seconde: de nieuwe stand gaat alsnog weg
    veeg(b, 120, 200, 120, 211, 10000);
    b.open(Scherm::START);
    b.klok(11001);
    assert(alles(b) == "28.target_temperature=19.5 ");
  }
  {  // Uit of Eco: vegen doet niets. Verwarmen haalt Eco eraf.
    auto b = huis_klaar();
    b.uit_homey(THERMOSTAAT, "nest_thermostat_eco", "true", 0);
    b.open(Scherm::KLIMAAT);
    assert(b.stand() == Stand::ECO);
    veeg(b, 120, 200, 120, 100, 10);
    b.klok(5000);
    assert(alles(b).empty());
    veeg(b, 200, 250, 100, 250, 5010);
    tik(b, 120, 160, 5012);                   // Eco staat aan: knop zet hem uit
    assert(alles(b) == "28.nest_thermostat_eco=false " && b.stand() == Stand::VERWARMEN);
    tik(b, 120, 160, 5015);                   // en weer aan
    assert(alles(b) == "28.nest_thermostat_eco=true " && b.stand() == Stand::ECO);
    tik(b, 50, 160, 5020);
    assert(alles(b) == "28.nest_thermostat_eco=false 28.nest_thermostat_mode=\"heat\" " && b.stand() == Stand::VERWARMEN);
    tik(b, 190, 160, 5030);
    assert(alles(b) == "28.nest_thermostat_mode=\"off\" " && b.stand() == Stand::UIT);
    b.uit_homey(THERMOSTAAT, "available", "false", 9000);
    assert(b.stand() == Stand::ONBEKEND);
    tik(b, 50, 160, 9010); tik(b, 120, 160, 9020);
    assert(alles(b).empty());
  }
  {  // Moods en Welterusten: pas na bevestigen
    auto b = huis_klaar();
    b.open(Scherm::MOODS);
    tik(b, 120, 80, 10);
    assert(alles(b) == "mood1 " && b.mood() == 1);
    tik(b, 120, 262, 20);
    assert(b.scherm() == Scherm::SLAAP && alles(b).empty());
    tik(b, 120, 275, 30);                     // Terug
    assert(b.scherm() == Scherm::MOODS && alles(b).empty());
    tik(b, 120, 262, 40);
    tik(b, 120, 215, 50);                     // Ja, start
    assert(alles(b) == "flow24 " && b.scherm() == Scherm::START);
  }
  {  // Rook gaat overal voor; een tik verbergt het twee minuten en bedient niets
    auto b = huis_klaar();
    b.open(Scherm::LAMPEN);
    b.neer(120, 200); b.beweeg(120, 100);
    b.uit_homey(ROOK, "alarm_smoke", "true", 1000);
    b.klok(1000);
    assert(b.rook() && !b.sleept());
    b.los(1010);
    assert(alles(b).empty() && b.rook());     // de veeg van net telt niet als tik
    tik(b, 120, 169, 2000);
    assert(!b.rook() && alles(b).empty());
    b.klok(121000);
    assert(!b.rook());
    b.klok(122001);
    assert(b.rook());
    b.uit_homey(ROOK, "available", "false", 122100);  // melder even weg: alarm blijft staan
    assert(b.rook());
    b.uit_homey(ROOK, "alarm_smoke", "false", 123000);
    assert(!b.rook());
    b.uit_homey(ROOK, "alarm_smoke", "true", 124000);
    assert(b.rook());                         // nieuw alarm is meteen zichtbaar
  }
  {  // Onbekende waarden: geen onzin versturen
    Bediening b;
    b.open(Scherm::LAMPEN);
    veeg(b, 120, 250, 120, 100, 10);
    tik(b, 120, 169, 20);
    b.open(Scherm::KLIMAAT);
    veeg(b, 120, 250, 120, 100, 30);
    b.klok(5000);
    assert(alles(b).empty() && b.stand() == Stand::ONBEKEND);
  }
  {  // Mislukt: korte melding
    auto b = huis_klaar();
    b.uit_homey(MUZIEK, "mislukt", "true", 100);
    b.klok(200);
    assert(b.melding() == "Niet gelukt");
    b.klok(3200);
    assert(b.melding().empty());
  }
  {  // Muziek
    auto b = huis_klaar();
    b.open(Scherm::MUZIEK);
    tik(b, 120, 154, 10);
    veeg(b, 120, 250, 120, 100, 20);
    assert(alles(b).empty());                 // speaker onbekend: niets sturen
    b.uit_homey(MUZIEK, "available", "true", 0);
    b.uit_homey(MUZIEK, "speaker_playing", "false", 0);
    b.uit_homey(MUZIEK, "volume_set", "0.10", 0);
    tik(b, 120, 154, 30);
    assert(alles(b) == "30.speaker_playing=true " && b.speelt());
    tik(b, 45, 154, 40); tik(b, 195, 154, 50);
    assert(alles(b) == "30.speaker_prev=true 30.speaker_next=true ");
    b.neer(120, 200); b.beweeg(120, 136);     // 0,2 scherm is 10 punten: rustig, het is geluid
    assert(b.volume_nu() == 20 && alles(b).empty());
    b.los(60);
    assert(alles(b) == "30.volume_set=0.20 ");
    veeg(b, 120, 20, 120, 319, 70);
    assert(alles(b) == "30.volume_set=0.00 ");
    tik(b, 120, 40, 80);
    assert(b.scherm() == Scherm::START);
  }
  {  // Muziek: opzij vegen toont de hoes. Volume werkt daar ook, de knoppen niet.
    auto b = huis_klaar();
    b.uit_homey(MUZIEK, "available", "true", 0); b.uit_homey(MUZIEK, "speaker_playing", "true", 0); b.uit_homey(MUZIEK, "volume_set", "0.10", 0);
    b.open(Scherm::MUZIEK);
    veeg(b, 200, 200, 60, 200, 10);
    assert(b.pagina() == 1 && b.paginas() == 2);
    tik(b, 120, 154, 20); tik(b, 120, 60, 30); tik(b, 195, 154, 40);
    assert(alles(b).empty() && b.scherm() == Scherm::MUZIEK);
    veeg(b, 120, 200, 120, 136, 50);
    assert(alles(b) == "30.volume_set=0.20 " && b.pagina() == 1);
    tik(b, 30, 30, 60);
    assert(b.scherm() == Scherm::START);
  }
  {  // Muziek: hoe ver het nummer is. Homey meldt dat alleen bij een wijziging, dus wij tellen door.
    auto b = huis_klaar();
    const uint32_t T = 1798135200;
    b.uit_homey(MUZIEK, "available", "true", 0); b.uit_homey(MUZIEK, "speaker_playing", "true", 0); b.uit_homey(MUZIEK, "volume_set", "0.10", 0);
    b.klok(0, T + 10);
    b.uit_homey(MUZIEK, "positie", "42 1798135200123", 0);
    assert(!b.verstreken());                               // lengte onbekend, zoals bij radio
    b.uit_homey(MUZIEK, "speaker_duration", "180", 0);
    assert(*b.verstreken() == 52 && b.duur() == 180);
    b.klok(5000, T + 15);
    assert(*b.verstreken() == 57);
    b.uit_homey(MUZIEK, "speaker_playing", "false", 5000);     // pauze: blijft staan
    b.uit_homey(MUZIEK, "positie", "42 1798135200123", 5000);  // oud bericht verandert niets
    b.klok(65000, T + 75);
    assert(*b.verstreken() == 57);
    b.open(Scherm::MUZIEK); tik(b, 120, 154, 65000);       // verder spelen vanaf hetzelfde punt
    b.klok(75000, T + 85);
    assert(b.speelt() && *b.verstreken() == 67);
    b.uit_homey(MUZIEK, "positie", "3 1798135285000", 75000);  // volgend nummer
    assert(*b.verstreken() == 3);
    b.klok(999000, T + 5000);
    assert(*b.verstreken() == 180);                        // nooit voorbij het eind
    b.klok(999000, 0);
    assert(!b.verstreken());                               // geen klok: liever geen balk dan een foute
    b.klok(999000, T); b.uit_homey(MUZIEK, "speaker_duration", "null", 0);
    assert(!b.verstreken());
    b.uit_homey(MUZIEK, "speaker_duration", "180", 0); b.uit_homey(MUZIEK, "positie", "null 5", 0); b.uit_homey(MUZIEK, "positie", "", 0);
    assert(b.verstreken() && *b.verstreken() >= 0);
  }
  {  // Bij Timer en Muziek blijft het scherm aan
    Bediening b;
    for (Scherm s : {Scherm::START, Scherm::LAMPEN, Scherm::KLIMAAT, Scherm::MOODS, Scherm::SLAAP, Scherm::WEER, Scherm::UPDATE}) {
      b.open(s); assert(!b.blijft_aan());
    }
    b.open(Scherm::TIMER); assert(b.blijft_aan());
    b.open(Scherm::MUZIEK); assert(b.blijft_aan());
  }
  {  // Weer: opzij vegen geeft de uren en daarna de dagen
    Bediening b;
    b.uit_homey(WEER, "uur4.temperature", "11.6", 0); b.uit_homey(WEER, "uur5.temperature", "99", 0);
    b.uit_homey(WEER, "dag0.time", "1798196400", 0); b.uit_homey(WEER, "dag5.temperatureMin", "3.9", 0);
    b.uit_homey(WEER, "dag5.temperatureMax", "7.8", 0); b.uit_homey(WEER, "dag5.iconId", "rain_light_day", 0);
    b.uit_homey(WEER, "dag6.temperatureMin", "99", 0); b.uit_homey(WEER, "dag", "1", 0); b.uit_homey(WEER, "dag/.time", "1", 0);
    assert(*b.weer.uren[4].temp == 11.6f && b.weer.dagen[0].tijd == 1798196400);
    assert(*b.weer.dagen[5].min == 3.9f && *b.weer.dagen[5].max == 7.8f && b.weer.dagen[5].beeld == Weerbeeld::REGEN);
    b.open(Scherm::WEER);
    for (int i : {1, 2, 0}) { veeg(b, 200, 200, 60, 200, 10); assert(b.pagina() == i); }
    b.uit_homey(WEER, "available", "false", 0);
    assert(!b.weer.dagen[5].min);
  }
  {  // Timer loopt door op andere schermen en meldt zich
    auto b = huis_klaar();
    b.open(Scherm::TIMER);
    assert(b.timer_min() == 15 && b.timer_rest() == 15 * 60);
    veeg(b, 120, 200, 120, 264, 10);          // 0,2 scherm is 14 minuten
    assert(b.timer_min() == 1);
    tik(b, 120, 214, 500);                    // snelknop 10
    assert(b.timer_min() == 10);
    veeg(b, 120, 170, 120, 211, 600);         // 9 minuten eraf
    assert(b.timer_min() == 1);
    tik(b, 120, 255, 1000);
    assert(b.timer_loopt() && b.timer_rest() == 60);
    veeg(b, 120, 200, 120, 100, 2000);
    assert(b.timer_min() == 1);               // tijdens het lopen verandert vegen niets
    b.open(Scherm::START);
    b.klok(31000);
    assert(b.timer_rest() == 30 && !b.timer_klaar());
    b.klok(61001);
    assert(b.timer_klaar() && !b.timer_loopt());
    tik(b, 120, 169, 62000);
    assert(!b.timer_klaar() && alles(b).empty() && b.scherm() == Scherm::START);
    b.open(Scherm::TIMER);
    tik(b, 120, 262, 70000); tik(b, 120, 240, 71000);  // start en stop
    b.klok(200000);
    assert(!b.timer_klaar() && !b.timer_loopt());
  }
  {  // Weer
    Bediening b;
    b.uit_homey(WEER, "temperature", "11.1", 0);
    b.uit_homey(WEER, "state", "Lichte regen", 0);
    b.uit_homey(WEER, "iconId", "rain_light_night", 0);
    b.uit_homey(WEER, "uur0.time", "1798135200", 0);
    b.uit_homey(WEER, "uur0.temperature", "10.47", 0);
    b.uit_homey(WEER, "uur9.temperature", "3", 0);
    assert(b.weer.nacht && b.weer.beeld == Weerbeeld::REGEN && *b.weer.temp == 11.1f);
    assert(b.weer.uren[0].tijd == 1798135200u && *b.weer.uren[0].temp == 10.47f);
    assert(weerbeeld("clouds_heavy_day") == Weerbeeld::WOLK && weerbeeld("clouds_light_day") == Weerbeeld::HALF);
    assert(weerbeeld("clear_day") == Weerbeeld::ZON && weerbeeld("clear_night") == Weerbeeld::MAAN);
    assert(weerbeeld("snow_day") == Weerbeeld::SNEEUW && weerbeeld("iets_nieuws") == Weerbeeld::WOLK);
  }
  {  // Bijwerken: nooit zonder dat je op Bijwerken tikt
    auto b = huis_klaar();
    b.open(Scherm::UPDATE);
    tik(b, 120, 215, 10);
    assert(alles(b).empty());                 // er is geen nieuwe versie
    b.update_versie = "0.3.0";
    tik(b, 120, 275, 20);
    assert(b.scherm() == Scherm::START && alles(b).empty());
    b.open(Scherm::UPDATE);
    tik(b, 120, 215, 30);
    assert(alles(b) == "update " && b.voortgang == 0);
    tik(b, 120, 275, 40); tik(b, 120, 215, 50);
    assert(b.scherm() == Scherm::UPDATE && alles(b).empty());  // tijdens het bijwerken doet tikken niets
    b.update_mislukt(100);
    assert(b.voortgang < 0 && b.melding() == "Niet gelukt");
  }
  {  // Linksboven is op elk scherm terug, ook als je vinger daarbij schuift; er verandert dan niets
    for (Scherm sch : {Scherm::LAMPEN, Scherm::KLIMAAT, Scherm::MOODS, Scherm::MUZIEK, Scherm::WEER, Scherm::TIMER, Scherm::FLOWS, Scherm::PANEEL, Scherm::KEUZE}) {
      auto b = huis_klaar();
      b.open(sch); b.neer(30, 30); b.los(10);
      assert(b.scherm() == Scherm::START);
      b.open(sch); b.neer(30, 30); b.beweeg(38, 55); assert(!b.sleept()); b.los(20);
      assert(b.scherm() == Scherm::START && alles(b).empty());
    }
  }
  {  // Flows van de ruimte: een tik start, met een vinkje; mislukt het, dan is dat weg
    auto b = huis_klaar();
    b.open(Scherm::FLOWS);
    assert(b.paginas() == 2);                 // zes zichtbaar; vasthouden staat standaard uit
    tik(b, 120, 79, 100);
    assert(alles(b) == "flow0 " && b.flow_gestart() == 0 && b.scherm() == Scherm::FLOWS);
    tik(b, 120, 79 + 4 * 47, 200);
    assert(alles(b) == "flow4 " && b.flow_gestart() == 4);
    b.klok(1800); assert(b.flow_gestart() == -1);
    tik(b, 120, 79 + 47, 2000);
    b.uit_homey(dev::AANTAL, "mislukt", "true", 2100);
    assert(alles(b) == "flow1 " && b.flow_gestart() == -1 && b.melding() == "Niet gelukt");
    tik(b, 120, 30, 3000); tik(b, 120, 310, 3000);
    assert(alles(b).empty());
    b.neer(120, 100); b.beweeg(120, 200); b.los(3100);  // vegen start niets
    assert(alles(b).empty() && !b.blijft_aan());
    veeg(b, 200, 200, 60, 200, 3150);
    tik(b, 120, 79, 3160); tik(b, 120, 79 + 47, 3170);  // op de tweede pagina staat er een
    assert(b.pagina() == 1 && alles(b) == "flow5 ");
    veeg(b, 60, 200, 200, 200, 3180);
    tik(b, 30, 62, 3200); assert(alles(b) == "flow0 ");  // de bovenste rij loopt door onder het pijltje
    tik(b, 30, 30, 3300); assert(b.scherm() == Scherm::START);
  }
  {  // Eerste keer: het paneel vraagt zelf waar het staat, zoekt en laat zien wat het vond
    Bediening b;
    Inhoud i;
    i.ruimtes = ruimte().ruimtes;
    assert(b.heeft(Scherm::LAMPEN) && !b.heeft_inhoud());  // nog niet te zeggen
    zet(b, i);
    assert(b.scherm() == Scherm::RUIMTE && b.paginas() == 1 && !b.heeft(Scherm::LAMPEN) && b.heeft(Scherm::WEER));
    tik(b, 30, 30, 10);
    assert(b.scherm() == Scherm::START);
    zet(b, i);
    assert(b.scherm() == Scherm::START);      // niet blijven zeuren
    b.open(Scherm::RUIMTE);
    tik(b, 120, 79 + 47, 20);
    assert(alles(b) == "ruimte:z1 " && b.zoekt() == "Kamer" && b.blijft_aan());
    tik(b, 120, 79, 30);
    assert(alles(b).empty());                 // tijdens het zoeken doet een rij niets
    zet(b, i);                                // een lijst van voor de keuze telt niet
    assert(b.zoekt() == "Kamer");
    zet(b, ruimte());
    assert(b.scherm() == Scherm::KEUZE && b.zoekt().empty() && b.ruimte() == "Kamer");
    b.open(Scherm::RUIMTE);
    tik(b, 120, 79 + 47, 40);                 // dezelfde ruimte: niet opnieuw zoeken
    assert(alles(b).empty() && b.scherm() == Scherm::KEUZE);
  }
  {  // Vinkjes: per soort een eigen pagina. Wat uit staat doet nergens aan mee.
    auto b = huis_klaar();
    b.open(Scherm::KEUZE);
    assert(b.paginas() == 5);                 // 6 lampen, 7 flows, 2 deuren
    auto v = b.vinkpagina();
    assert(std::string(v.kop) == "Lampen" && v.rijen.size() == 5 && b.aangevinkt(*v.rijen[1]));
    tik(b, 120, 79 + 47, 10);
    assert(alles(b) == "vink:l1 " && !b.aangevinkt(*v.rijen[1]) && b.zicht_lampen().size() == 5);
    b.open(Scherm::LAMPEN);
    tik(b, 120, 169, 20);
    assert(alles(b) == "0.onoff=false ");     // lamp 1 brandt ook, maar hoort er niet meer bij
    b.open(Scherm::KEUZE);
    for (int i = 0; i < 3; i++) veeg(b, 200, 300, 60, 300, 30);
    v = b.vinkpagina();
    assert(std::string(v.kop) == "Flows" && v.rijen.size() == 2 && !b.aangevinkt(*v.rijen[1]));
    tik(b, 120, 79 + 47, 40); tik(b, 120, 79 + 2 * 47, 50);
    assert(alles(b) == "vink:f6 " && b.zicht_flows().size() == 7);
    veeg(b, 200, 300, 60, 300, 60);
    assert(std::string(b.vinkpagina().kop) == "Deuren en ramen");
    b.uit_homey(dev::CONTACT, "alarm_contact", "true", 70); b.uit_homey(dev::CONTACT + 1, "alarm_contact", "false", 70);
    assert(b.status().tekst == "Voordeur open · 17,3°" && b.status().let_op);
    tik(b, 120, 79, 80);
    assert(b.status().tekst == "Alles dicht · 17,3° binnen");
    tik(b, 120, 79, 90);
    assert(b.status().let_op && alles(b) == "vink:c0 vink:c0 ");
    // Na opnieuw opstarten: dezelfde vinkjes
    auto c = huis_klaar();
    zet(c, ruimte(), {kenmerk("l1"), kenmerk("f6")});
    assert(c.zicht_lampen().size() == 5 && c.zicht_flows().size() == 7);
  }
  {  // Menu van het paneel
    auto b = huis_klaar();
    const Scherm naar[] = {Scherm::RUIMTE, Scherm::KEUZE, Scherm::LICHT, Scherm::MELDERS, Scherm::UPDATE};
    for (int i = 0; i < 5; i++) { b.open(Scherm::PANEEL); tik(b, 120, 79 + 47 * i, 10); assert(b.scherm() == naar[i]); }
    for (Scherm s : {Scherm::LICHT, Scherm::MELDERS}) { b.open(s); tik(b, 30, 30, 10); assert(b.scherm() == Scherm::PANEEL); }
    b.open(Scherm::PANEEL); veeg(b, 200, 300, 60, 300, 10);
    tik(b, 120, 79 + 47, 10); assert(b.scherm() == Scherm::PANEEL);  // daar staat niets
    tik(b, 120, 79, 10); assert(b.scherm() == Scherm::OPNIEUW);
    assert(alles(b).empty());
    tik(b, 120, 275, 20);
    assert(b.scherm() == Scherm::PANEEL && alles(b).empty());
    b.open(Scherm::OPNIEUW);
    tik(b, 20, 20, 25); assert(b.scherm() == Scherm::OPNIEUW);
    tik(b, 120, 215, 30);
    assert(alles(b) == "opnieuw ");
    b.open(Scherm::RUIMTE); tik(b, 30, 30, 40);
    assert(b.scherm() == Scherm::PANEEL);
  }
  {  // Kale ruimte: grijze rondjes en nergens onzin versturen
    Bediening b;
    Inhoud i;
    i.id = "z2"; i.naam = "Zolder"; i.ruimtes = ruimte().ruimtes;
    zet(b, i);
    for (Scherm s : {Scherm::LAMPEN, Scherm::KLIMAAT, Scherm::MOODS, Scherm::MUZIEK, Scherm::FLOWS}) {
      assert(!b.heeft(s));
      b.open(s);
      assert(b.paginas() == (s == Scherm::MUZIEK ? 2 : 1));
      for (int y = 70; y < 320; y += 20) for (int x = 20; x < 240; x += 40) tik(b, x, y, 10);
      veeg(b, 120, 250, 120, 100, 20);
      b.klok(5000);
      assert(alles(b).empty());
    }
    assert(b.scherm() == Scherm::FLOWS && b.status().tekst == "Zolder" && !b.status().let_op);
    b.uit_homey(3, "onoff", "true", 0); b.uit_homey(dev::CONTACT + 5, "alarm_contact", "true", 0);  // bestaan niet
    assert(!b.iets_aan() && !b.status().let_op);
    // Zonder thermostaat komt de temperatuur van een sensor
    i.thermometer = {"q", "Sensor"};
    zet(b, i);
    b.uit_homey(dev::THERMOMETER, "measure_temperature", "19.5", 0);
    assert(b.status().tekst == "Binnen 19,5°");
  }
  {  // Lampen die weinig kunnen: geen lege pagina's, en vegen stuurt geen dimstand naar een lamp die dat niet kent
    auto b = huis_klaar();
    auto i = ruimte();
    i.lampen = {{"a", "Aan-uit"}, {"b", "Dimbaar", Ding::DIM}};
    zet(b, i);
    b.open(Scherm::LAMPEN);
    assert(b.paginas() == 2);
    for (int n : {0, 1}) { b.uit_homey(n, "available", "true", 0); b.uit_homey(n, "onoff", "false", 0); }
    veeg(b, 120, 250, 120, 186, 30);
    assert(alles(b) == "0.onoff=true 1.dim=0.26 1.onoff=true ");
    veeg(b, 200, 300, 60, 300, 40);
    assert(b.blad() == Blad::LIJST);
  }
  {  // Veel lampen: de lijst loopt door op een volgende pagina, letters zijn verschillend
    auto b = huis_klaar();
    auto i = ruimte();
    i.lampen.clear();
    for (int n = 0; n < 16; n++) i.lampen.push_back({"x" + std::to_string(n), "Énorme lamp", Ding::DIM | Ding::WIT});
    zet(b, i);
    for (int n = 0; n < 16; n++) { b.uit_homey(n, "available", "true", 0); b.uit_homey(n, "onoff", "true", 0); b.uit_homey(n, "light_temperature", "0.5", 0); }
    b.open(Scherm::LAMPEN);
    assert(b.paginas() == 5);                 // knop, wit en drie keer de lijst
    veeg(b, 200, 300, 60, 300, 10);
    for (auto &p : b.bollen()) assert(p.x >= 24 && p.x <= 216);
    veeg(b, 60, 300, 200, 300, 20); veeg(b, 60, 300, 200, 300, 30);
    assert(b.lijst_pagina() == 2);
    tik(b, 120, 46 + 43 * 3 + 20, 40);
    assert(alles(b) == "15.onoff=false ");
    tik(b, 120, 46 + 43 * 4 + 20, 50);
    assert(alles(b).empty());
    for (size_t n = 0; n < 16; n++) for (size_t k = 0; k < n; k++) assert(b.lampen[n].kort != b.lampen[k].kort);
    assert(b.lampen[0].kort == "ÉL");
  }
  {  // Thermostaat van een ander merk: verwarmen of uit, geen Eco. En een die geen uit kent.
    auto b = huis_klaar();
    auto i = ruimte();
    i.thermostaat = {"t2", "Ander merk", Ding::STAND};
    zet(b, i);
    assert(b.stand() == Stand::ONBEKEND && !b.binnen);
    b.uit_homey(THERMOSTAAT, "available", "true", 0); b.uit_homey(THERMOSTAAT, "thermostat_mode", "auto", 0); b.uit_homey(THERMOSTAAT, "target_temperature", "20", 0);
    assert(b.stand() == Stand::AUTO && b.standen() == (std::vector<Stand>{Stand::VERWARMEN, Stand::AUTO, Stand::UIT}));
    b.open(Scherm::KLIMAAT);
    veeg(b, 200, 300, 60, 300, 10);
    tik(b, 190, 160, 20);
    assert(alles(b) == "28.thermostat_mode=\"off\" " && b.stand() == Stand::UIT);
    tik(b, 120, 160, 30);
    assert(alles(b) == "28.thermostat_mode=\"auto\" " && b.stand() == Stand::AUTO);  // terug naar hoe hij stond
    i.thermostaat = {"t3", "Simpel", 0};
    zet(b, i);
    b.open(Scherm::KLIMAAT);
    b.uit_homey(THERMOSTAAT, "available", "true", 0); b.uit_homey(THERMOSTAAT, "target_temperature", "20", 0);
    assert(b.paginas() == 1 && b.stand() == Stand::VERWARMEN);
    veeg(b, 120, 200, 120, 168, 100); b.klok(1200);
    assert(alles(b) == "28.target_temperature=21.5 ");
  }
  {  // Rook: elke melder in huis telt, met zijn eigen naam, ook als de lijst intussen verandert
    auto b = huis_klaar();
    b.uit_homey(ROOK + 1, "alarm_smoke", "true", 1000);
    assert(b.rook() && b.rook_naam() == "Rook zolder");
    auto i = ruimte();
    i.rook = {{"r1", "Rook zolder"}, {"r9", "Nieuw"}};
    zet(b, i);
    assert(b.rook() && b.rook_naam() == "Rook zolder");
    b.uit_homey(ROOK, "alarm_smoke", "false", 2000);
    assert(!b.rook());
  }
  {  // Moods op meer pagina's; op een lege plek gebeurt niets
    auto b = huis_klaar();
    b.open(Scherm::MOODS);
    veeg(b, 200, 200, 60, 200, 10);
    tik(b, 40, 80, 20); tik(b, 120, 80, 30);
    assert(b.pagina() == 1 && alles(b) == "mood6 " && b.mood() == 6);
  }
  {  // Led: knippert rood bij rook, geel als de timer klaar is, en is anders uit
    auto b = huis_klaar();
    auto led = [&](uint32_t nu) { const auto l = b.led(nu); return std::string(l.rood ? "R" : "") + (l.groen ? "G" : ""); };
    assert(led(0).empty() && led(600).empty());
    b.open(Scherm::TIMER); tik(b, 120, 262, 0); b.klok(3600001);
    assert(b.timer_klaar() && led(3600000) == "RG" && led(3600600).empty());
    b.uit_homey(ROOK, "alarm_smoke", "true", 3600700);
    assert(b.rook() && led(3601000) == "R" && led(3601600).empty());  // rook gaat voor
  }
  {  // Airco: eigen bereik en standen. Alleen knoppen voor wat hij kan; een onbekende stand krijgt er pas een als hij zo staat.
    auto b = huis_klaar();
    auto i = ruimte();
    i.thermostaat = {"t4", "Airco", Ding::STAND};
    zet(b, i);
    b.uit_homey(THERMOSTAAT, "available", "true", 0);
    b.uit_homey(THERMOSTAAT, "thermostat_mode.values", "off,cool,auto,dry,", 0);
    b.uit_homey(THERMOSTAAT, "target_temperature.min", "16", 0); b.uit_homey(THERMOSTAAT, "target_temperature.max", "30", 0);
    b.uit_homey(THERMOSTAAT, "target_temperature.step", "1", 0);
    b.uit_homey(THERMOSTAAT, "thermostat_mode", "cool", 0); b.uit_homey(THERMOSTAAT, "target_temperature", "24", 0);
    assert(b.stand() == Stand::KOELEN && b.standen() == (std::vector<Stand>{Stand::KOELEN, Stand::AUTO, Stand::UIT}));
    b.open(Scherm::KLIMAAT);
    veeg(b, 120, 250, 120, 100, 100); b.klok(1200);
    assert(alles(b) == "28.target_temperature=30.0 ");
    veeg(b, 200, 300, 60, 300, 1300);
    tik(b, 190, 160, 1400);
    assert(alles(b) == "28.thermostat_mode=\"off\" ");
    b.uit_homey(THERMOSTAAT, "thermostat_mode", "dry", 9000);
    assert(b.stand() == Stand::AAN && b.standen().size() == 4);
    tik(b, 165, 230, 9100);                   // vier knoppen: twee bij twee, rechtsonder is Uit
    assert(alles(b) == "28.thermostat_mode=\"off\" ");
    b.uit_homey(THERMOSTAAT, "target_temperature.min", "90", 0);  // onzin verandert het bereik niet
    assert(b.bereik().min == 16 && b.bereik().max == 30);
    zet(b, ruimte());                         // andere thermostaat: weer het gewone bereik
    assert(b.bereik().max == 25);
  }
  {  // Nest noemt altijd koelen: geen knop, tot hij echt zo staat. Dan hoort de doeltemperatuur er niet bij.
    auto b = huis_klaar();
    b.uit_homey(THERMOSTAAT, "nest_thermostat_mode.values", "off,heat,cool,heatcool,", 0);
    assert(b.standen() == (std::vector<Stand>{Stand::VERWARMEN, Stand::ECO, Stand::UIT}) && b.instelbaar());
    b.uit_homey(THERMOSTAAT, "nest_thermostat_mode", "cool", 0);
    assert(b.standen().size() == 4 && b.stand() == Stand::KOELEN && !b.instelbaar());
    b.open(Scherm::KLIMAAT); veeg(b, 120, 250, 120, 100, 100); b.klok(1200);
    assert(alles(b).empty());
  }
  {  // Knoppen overlappen niet en liggen op het scherm
    for (int n = 1; n <= 5; n++)
      for (int i = 0; i < n; i++) {
        const Plek p = knop_plek(i, n);
        assert(p.x >= 16 && p.x + 58 <= 224 && p.y >= 90 && p.y + 80 <= 300 && knop_op(p.x + 29, p.y + 29, n) == i && knop_op(p.x + 29, p.y + 70, n) == i);
      }
    for (int n : {6, 7})                      // rondjes op het startscherm, om Lampen heen en boven de balk
      for (int i = 0; i < n; i++) {
        const Plek p = app_plek(i, n), q = app_plek((i + 1) % n, n);
        const int r = n == 6 ? 33 : 30;
        assert(p.x - r >= 12 && p.x + r <= 228 && p.y - r >= 12 && p.y + r <= 262);
        assert(std::hypot(p.x - q.x, p.y - q.y) >= 2 * r + 5 && std::hypot(p.x - 120, p.y - 138) >= r + 40 + 5);
      }
  }
  {  // Zonwering: alles samen, vegen in stappen, en elk apart. Elke soort krijgt zijn eigen opdracht.
    auto b = huis_klaar();
    auto i = ruimte();
    i.zonwering = {{"g0", "Links", Ding::POSITIE}, {"g1", "Rechts", Ding::POSITIE | Ding::RICHTING}, {"g2", "Screen", Ding::RICHTING},
                   {"g3", "Luik", Ding::SLUIT}, {"g4", "Zonnescherm", Ding::POSITIE, false}};
    assert(!b.heeft(Scherm::ZONWERING));
    zet(b, i);
    assert(b.heeft(Scherm::ZONWERING) && b.paginas() == 1);
    b.open(Scherm::ZONWERING);
    assert(b.paginas() == 2);
    tik(b, 49, 160, 10); veeg(b, 120, 250, 120, 100, 20);
    assert(alles(b).empty());                 // nog niet gelezen: niets sturen
    for (int n = 0; n < 5; n++) b.uit_homey(dev::ZON + n, "available", "true", 0);
    b.uit_homey(dev::ZON, "windowcoverings_set", "0", 0); b.uit_homey(dev::ZON + 1, "windowcoverings_set", "1", 0);
    b.uit_homey(dev::ZON + 1, "windowcoverings_state", "down", 0);  // de stand zegt meer dan de richting
    b.uit_homey(dev::ZON + 2, "windowcoverings_state", "up", 0); b.uit_homey(dev::ZON + 2, "windowcoverings_state", "idle", 0);
    b.uit_homey(dev::ZON + 3, "windowcoverings_closed", "true", 0);
    assert(*b.zon_stand() == 50);
    tik(b, 49, 160, 30);
    assert(alles(b) == "16.windowcoverings_set=1.00 17.windowcoverings_set=1.00 18.windowcoverings_state=\"up\" 19.windowcoverings_closed=false " && *b.zon_stand() == 100);
    tik(b, 120, 160, 40);                     // stop: alleen wie dat kan
    assert(alles(b) == "17.windowcoverings_state=\"idle\" 18.windowcoverings_state=\"idle\" ");
    b.neer(120, 200); b.beweeg(120, 232);     // 0,1 scherm = 13 procent, afgerond op 85
    assert(b.sleept() && *b.zon_stand() == 85 && alles(b).empty());
    b.los(50);
    assert(alles(b) == "16.windowcoverings_set=0.85 17.windowcoverings_set=0.85 ");  // een luik kent geen tussenstand
    tik(b, 190, 160, 60);
    assert(alles(b) == "16.windowcoverings_set=0.00 17.windowcoverings_set=0.00 18.windowcoverings_state=\"down\" 19.windowcoverings_closed=true ");
    veeg(b, 200, 300, 60, 300, 70);
    tik(b, 100, 46 + 43 + 20, 80);
    assert(b.pagina() == 1 && alles(b) == "17.windowcoverings_set=1.00 ");
    b.uit_homey(dev::ZON + 1, "available", "false", 90);
    tik(b, 100, 46 + 43 + 20, 100); tik(b, 100, 46 + 43 * 4 + 20, 110);
    assert(alles(b).empty());                 // onbereikbaar, en het zonnescherm heeft geen vinkje
    tik(b, 30, 30, 120);
    assert(b.scherm() == Scherm::START);
  }
  {  // Rookmelder weg of bijna leeg: dat staat in de balk, om en om met de status
    auto b = huis_klaar();
    b.uit_homey(dev::CONTACT, "alarm_contact", "false", 0); b.uit_homey(dev::CONTACT + 1, "alarm_contact", "false", 0);
    b.uit_homey(ROOK, "available", "true", 0); b.uit_homey(ROOK, "measure_battery", "36", 0); b.uit_homey(ROOK, "alarm_smoke", "null", 0);
    assert(b.regels().size() == 1 && b.regels()[0].tekst == b.status().tekst);
    b.uit_homey(ROOK, "measure_battery", "20", 0);
    assert(b.regels().size() == 2 && b.regels()[1].tekst == "Rookmelder bijna leeg" && !b.regels()[1].let_op);
    b.uit_homey(ROOK + 1, "available", "false", 0);
    assert(b.regels().size() == 3 && b.regels()[1].tekst == "Rookmelder onbereikbaar" && b.regels()[1].let_op);
    b.uit_homey(ROOK, "available", "false", 0);
    assert(b.regels().size() == 2 && b.regels()[1].tekst == "2 rookmelders onbereikbaar" && !b.rook());
    auto i = ruimte();
    i.rook = {{"r1", "Rook zolder"}}; i.meer_rook = 2; i.meer_contacten = 1;
    zet(b, i);
    assert(b.regels()[1].tekst == "Rookmelder onbereikbaar" && b.regels()[2].tekst == "2 rookmelders niet gevolgd");
    b.uit_homey(ROOK + 1, "alarm_smoke", "true", 0);  // die is er niet meer
    assert(!b.rook());
  }
  {  // Helderheid kiezen. Een alarm is altijd fel.
    auto b = huis_klaar();
    b.open(Scherm::LICHT);
    tik(b, 120, 79 + 2 * 47, 10); tik(b, 120, 79 + 3 * 47, 20);
    assert(b.licht_keuze == Licht::ZACHT && b.licht_nu(true) < 0.2f);
    const auto o = b.ophalen();
    assert(o.size() == 1 && o[0].soort == Opdracht::LICHT && o[0].nr == 2);
    b.uit_homey(ROOK, "alarm_smoke", "true", 1000); b.klok(1000);
    assert(b.licht_nu(true) == 1.0f);
  }
  puts("bediening: alle tests geslaagd");
}
