#pragma once
// Regels voor de instelpagina, los van ESPHome zodat ze op de computer te testen zijn.
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

namespace instellingen {

struct Invoer {
  std::string ssid, wachtwoord, adres, sleutel;
};

/// Alleen IPv4-adressen in huis: de Homey-sleutel gaat onversleuteld over het netwerk.
inline bool prive_adres(const std::string &a) {
  int deel[4] = {0}, n = 0, cijfers = 0;
  for (char c : a) {
    if (c == '.') {
      if (!cijfers || ++n > 3) return false;
      cijfers = 0;
    } else if (c >= '0' && c <= '9') {
      if (++cijfers > 3) return false;
      deel[n] = deel[n] * 10 + (c - '0');
      if (deel[n] > 255) return false;
    } else {
      return false;
    }
  }
  if (n != 3 || !cijfers) return false;
  return deel[0] == 10 || (deel[0] == 172 && deel[1] >= 16 && deel[1] <= 31) || (deel[0] == 192 && deel[1] == 168);
}

/// Geeft een uitleg voor de gebruiker, of nullptr als alles klopt.
inline const char *fout(const Invoer &i, bool heeft_sleutel, const std::string &huidig_adres = "") {
  if (i.ssid.empty() || i.ssid.size() > 32) return "Kies een wifinetwerk.";
  const size_t w = i.wachtwoord.size();
  const bool hex = i.wachtwoord.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos;
  if (w && (w < 8 || w > 64 || (w == 64 && !hex))) return "Het wifiwachtwoord heeft 8 tot 63 tekens.";
  if (!prive_adres(i.adres)) return "Vul het IP-adres van Homey in, bijvoorbeeld 192.168.1.20.";
  if (i.sleutel.empty()) {
    if (!heeft_sleutel) return "Vul de API-sleutel van Homey in.";
    // Anders zou een opgeslagen sleutel naar een ander apparaat gestuurd kunnen worden.
    if (i.adres != huidig_adres) return "Vul bij een ander Homey-adres ook de API-sleutel opnieuw in.";
    return nullptr;
  }
  if (i.sleutel.size() < 20 || i.sleutel.size() > 200) return "De API-sleutel is niet volledig.";
  for (char c : i.sleutel)
    if (c <= ' ' || c > '~') return "De API-sleutel bevat een teken dat niet kan kloppen.";
  return nullptr;
}

/// De tijdzone van de telefoon: seconden ten westen van Greenwich, en wanneer de klok verspringt.
struct Klokwissel { int maand, week, dag, seconde; };  // week 5 is de laatste van de maand, dag 0 is zondag
struct Tijdzone {
  int winter, zomer;
  Klokwissel begin, eind;  // van de zomertijd; maand 0 als die er niet is
};
inline std::optional<Tijdzone> tijdzone(const std::string &s) {
  Tijdzone t{};
  int op = 0;
  if (std::sscanf(s.c_str(), "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d%n", &t.winter, &t.zomer, &t.begin.maand, &t.begin.week, &t.begin.dag, &t.begin.seconde,
                  &t.eind.maand, &t.eind.week, &t.eind.dag, &t.eind.seconde, &op) != 10 || op != (int) s.size())
    return std::nullopt;
  auto afstand = [](int v) { return v >= -14 * 3600 && v <= 14 * 3600; };
  if (!afstand(t.winter) || !afstand(t.zomer)) return std::nullopt;
  if (t.begin.maand == 0 && t.eind.maand == 0 && t.winter == t.zomer) return t;
  for (const Klokwissel &k : {t.begin, t.eind})
    if (k.maand < 1 || k.maand > 12 || k.week < 1 || k.week > 5 || k.dag < 0 || k.dag > 6 || k.seconde < 0 || k.seconde >= 86400) return std::nullopt;
  return t;
}

/// Tien tekens zonder 0/o en 1/i/l, zodat je het van het scherm kunt overtypen.
template<typename Toeval> std::string maak_wachtwoord(Toeval toeval) {
  static const char TEKENS[] = "abcdefghjkmnpqrstuvwxyz23456789";
  std::string w;
  while (w.size() < 10) w += TEKENS[toeval() % (sizeof(TEKENS) - 1)];
  return w;
}

/// Inhoud van een QR-code waarmee een telefoon direct met het netwerk verbindt.
inline std::string wifi_qr(const std::string &ssid, const std::string &wachtwoord) {
  auto veilig = [](const std::string &s) {
    std::string r;
    for (char c : s) {
      if (c == '\\' || c == ';' || c == ',' || c == ':' || c == '"') r += '\\';
      r += c;
    }
    return r;
  };
  return "WIFI:T:WPA;S:" + veilig(ssid) + ";P:" + veilig(wachtwoord) + ";;";
}

}  // namespace instellingen
