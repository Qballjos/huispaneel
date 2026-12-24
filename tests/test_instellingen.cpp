#include "../components/captive_portal/instellingen.h"
#include <cassert>
#include <cstdio>
using namespace instellingen;

int main() {
  const std::string sleutel(40, 'a');
  Invoer goed{"Thuis", "geheim123", "192.168.1.20", sleutel};
  assert(!fout(goed, false));
  auto met = [&](auto wijzig) { Invoer i = goed; wijzig(i); return i; };
  // wifi
  assert(fout(met([](Invoer &i) { i.ssid = ""; }), false));
  assert(!fout(met([](Invoer &i) { i.ssid = std::string(32, 'x'); }), false));
  assert(fout(met([](Invoer &i) { i.ssid = std::string(33, 'x'); }), false));
  assert(!fout(met([](Invoer &i) { i.wachtwoord = ""; }), false));  // open netwerk
  assert(fout(met([](Invoer &i) { i.wachtwoord = "1234567"; }), false));
  assert(!fout(met([](Invoer &i) { i.wachtwoord = std::string(63, 'g'); }), false));
  assert(!fout(met([](Invoer &i) { i.wachtwoord = std::string(64, 'a'); }), false));  // hexsleutel
  assert(fout(met([](Invoer &i) { i.wachtwoord = std::string(64, 'g'); }), false));
  // de sleutel gaat onversleuteld over het netwerk: alleen adressen in huis
  for (const char *a : {"10.0.0.1", "172.16.0.1", "172.31.255.254", "192.168.4.2"}) assert(prive_adres(a));
  for (const char *a : {"", "8.8.8.8", "172.15.0.1", "172.32.0.1", "192.169.1.1", "192.168.1", "192.168.1.256",
                        "192.168.1.1.1", "192.168.1.1/x", "192.168..1", " 192.168.1.1", "192.168.1.1 ", "192.168.1.0001",
                        "homey.example.com", "10.0.0.1@8.8.8.8"})
    assert(!prive_adres(a));
  assert(fout(met([](Invoer &i) { i.adres = "8.8.8.8"; }), false));
  // sleutel: leeg mag alleen als er al een staat, en nooit samen met een ander adres
  auto leeg = met([](Invoer &i) { i.sleutel = ""; });
  assert(fout(leeg, false));
  assert(!fout(leeg, true, "192.168.1.20"));
  assert(fout(leeg, true, "192.168.1.21"));
  assert(fout(met([](Invoer &i) { i.sleutel = "kort"; }), false));
  assert(fout(met([](Invoer &i) { i.sleutel = std::string(201, 'a'); }), false));
  assert(fout(met([&](Invoer &i) { i.sleutel = sleutel + "\r\nX: y"; }), false));  // geen extra HTTP-regels
  // wachtwoord van het bordje
  uint32_t n = 0;
  auto w = maak_wachtwoord([&] { return n++ * 2654435761u; });
  assert(w.size() == 10);
  assert(w.find_first_of("0o1li") == std::string::npos);
  assert(maak_wachtwoord([] { return 0xFFFFFFFFu; }).size() == 10);
  // tijdzone van de telefoon
  auto nl = tijdzone("-3600,-7200,3,5,0,7200,10,5,0,10800");
  assert(nl && nl->winter == -3600 && nl->zomer == -7200 && nl->begin.maand == 3 && nl->eind.seconde == 10800);
  assert(tijdzone("-19800,-19800,0,0,0,0,0,0,0,0"));
  for (const char *f : {"", "x", "1,2,3", "-3600,-7200,13,5,0,7200,10,5,0,10800", "-3600,-7200,3,6,0,7200,10,5,0,10800", "999999,0,3,5,0,0,10,5,0,0",
                        "-3600,-7200,0,0,0,0,0,0,0,0", "-3600,-7200,3,5,0,7200,10,5,0,10800;x"})
    assert(!tijdzone(f));
  // QR-code
  assert(wifi_qr("Huis", "abc") == "WIFI:T:WPA;S:Huis;P:abc;;");
  assert(wifi_qr("a;b", "c\\d") == "WIFI:T:WPA;S:a\\;b;P:c\\\\d;;");
  puts("instellingen: tests geslaagd");
}
