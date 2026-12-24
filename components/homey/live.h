#pragma once
// Live meeluisteren met Homey, los van ESPHome zodat het op de computer te testen is.
// Homey spreekt Socket.IO 2 over een websocket: aanmelden met de sleutel, dan per apparaat een abonnement.
// Dit is alleen de taal. De websocket zelf zit in homey.cpp, wat er met de berichten gebeurt in motor.h.
#include <cstdint>
#include <cctype>
#include <functional>
#include <string>
#include <vector>
#include "lezer.h"

namespace esphome::homey {

class Live {
 public:
  static constexpr const char *PAD = "/socket.io/?EIO=3&transport=websocket";
  enum class Fase : uint8_t { UIT, OPENEN, AANMELDEN, NAAMRUIMTE, KLAAR, WEG, GEWEIGERD };
  using Stuur = std::function<void(const std::string &)>;
  /// Een nieuwe waarde van een apparaat. Zonder cap: het abonnement op dit apparaat loopt.
  using Terug = std::function<void(const std::string &id, const std::string &cap, const std::string &waarde)>;

  Live(Stuur stuur, Terug terug) : stuur_(std::move(stuur)), terug_(std::move(terug)) {}

  /// De websocket is open. ids: de apparaten om te volgen.
  void begin(const std::string &sleutel, std::vector<std::string> ids, uint32_t nu) {
    this->ids_ = std::move(ids);
    this->sleutel_ = sleutel;
    this->nr_ = 0;
    this->ns_.clear();
    this->nieuw_bericht_();
    this->gehoord_ = this->gepingd_ = this->gevraagd_ = nu;
    // Een sleutel hoort alleen gewone tekens te hebben; iets anders zou het bericht breken.
    const bool goed = !sleutel.empty() && sleutel.find_first_of("\"\\\r\n") == std::string::npos;
    this->fase_ = goed ? Fase::OPENEN : Fase::GEWEIGERD;
  }
  void stop() {
    this->fase_ = Fase::UIT;
    this->ids_.clear();
    this->sleutel_.clear();
  }
  Fase fase() const { return this->fase_; }
  bool bezig() const { return this->fase_ >= Fase::OPENEN && this->fase_ <= Fase::KLAAR; }

  /// Een stuk van een bericht. einde: hiermee is het bericht compleet.
  void voer(const char *s, size_t n, bool einde, uint32_t nu) {
    if (!this->bezig()) return;
    this->gehoord_ = nu;
    size_t i = 0;
    for (; i < n && !this->json_; i++) {
      if (s[i] == '[' || s[i] == '{') this->json_ = true, i--;
      else if (this->kop_.size() < 80) this->kop_ += s[i];
    }
    if (this->json_ && i < n) this->lezer_.voer(s + i, n - i);
    if (!einde) return;
    this->bericht_(nu);
    this->nieuw_bericht_();
  }

  /// Regelmatig aanroepen: houdt de verbinding wakker en merkt dat hij dood is.
  void tik(uint32_t nu) {
    if (!this->bezig()) return;
    const bool wacht = this->fase_ != Fase::KLAAR || this->nr_ < this->ids_.size();
    if (nu - this->gehoord_ >= STIL_MS || (wacht && nu - this->gevraagd_ >= ANTWOORD_MS)) {
      this->fase_ = Fase::WEG;
      return;
    }
    if (nu - this->gepingd_ < PING_MS) return;
    this->gepingd_ = nu;
    this->stuur_("2");
  }

 protected:
  static constexpr uint32_t PING_MS = 25000, STIL_MS = 60000, ANTWOORD_MS = 10000;

  void nieuw_bericht_() {
    this->kop_.clear();
    this->json_ = this->fout_ = false;
    this->uri_.clear(); this->soort_.clear(); this->cap_.clear(); this->waarde_.clear(); this->nieuwe_ns_.clear();
    this->bereikbaar_.clear();
    this->heeft_waarde_ = false;
    this->lezer_ = Lezer([this](const Pad &p, const std::string &w) { this->waarde_lezen_(p, w); }, true);
  }
  void waarde_lezen_(const Pad &p, const std::string &w) {
    const bool los = p[1].empty();
    if (p[0] == "0") {
      if (los) this->uri_ = w;
      if (!los || w != "null") this->fout_ = true;  // eerste plaats in een antwoord: null of de fout
    } else if (p[0] == "1") {
      if (los) this->soort_ = w;
      if (p[1] == "namespace" && p[2].empty()) this->nieuwe_ns_ = w;
    } else if (p[0] == "2" && p[2].empty()) {
      if (p[1] == "capabilityId") this->cap_ = w;
      if (p[1] == "value") this->waarde_ = w, this->heeft_waarde_ = true;
      if (p[1] == "available") this->bereikbaar_ = w;
    }
  }

  void bericht_(uint32_t nu) {
    const std::string &k = this->kop_;
    if (k.empty() || k[0] == '0' || k[0] == '3') return;  // begroeting en antwoord op de ping
    if (k[0] == '2') return this->stuur_("3");
    if (k[0] != '4' || k.size() < 2) {
      if (k[0] == '1') this->fase_ = Fase::WEG;
      return;
    }
    const char soort = k[1];  // 0 verbonden, 1 verbroken, 2 bericht, 3 antwoord, 4 fout
    std::string ns, nr = k.substr(2);
    if (!nr.empty() && nr[0] == '/') {
      const size_t komma = nr.find(',');
      ns = nr.substr(0, komma);
      nr = komma == std::string::npos ? "" : nr.substr(komma + 1);
    }
    if (soort == '1' || soort == '4') {
      this->fase_ = Fase::WEG;
    } else if (soort == '0' && ns.empty() && this->fase_ == Fase::OPENEN) {
      this->fase_ = Fase::AANMELDEN;
      this->gevraagd_ = nu;
      this->stuur_("420[\"handshakeClient\",{\"token\":\"" + this->sleutel_ + "\"}]");
      this->sleutel_.clear();
    } else if (soort == '3' && ns.empty() && this->fase_ == Fase::AANMELDEN) {
      if (this->fout_ || !goede_ns_(this->nieuwe_ns_)) {
        this->fase_ = Fase::GEWEIGERD;
        return;
      }
      this->ns_ = this->nieuwe_ns_;
      this->fase_ = Fase::NAAMRUIMTE;
      this->gevraagd_ = nu;
      this->stuur_("40" + this->ns_ + ",");
    } else if (ns != this->ns_ || ns.empty()) {
      return;
    } else if (soort == '0' && this->fase_ == Fase::NAAMRUIMTE) {
      this->fase_ = Fase::KLAAR;
      this->abonneer_(nu);
    } else if (soort == '3' && this->fase_ == Fase::KLAAR && this->nr_ < this->ids_.size() && nr == std::to_string(this->nr_)) {
      const std::string id = this->ids_[this->nr_++];
      const bool goed = !this->fout_;
      this->abonneer_(nu);
      if (goed) this->terug_(id, "", "");  // geweigerd: dit apparaat vraagt het paneel gewoon zelf op
    } else if (soort == '2' && this->fase_ == Fase::KLAAR && this->uri_.compare(0, URI.size(), URI) == 0) {
      const std::string id = this->uri_.substr(URI.size());
      if (this->soort_ == "capability" && !this->cap_.empty() && this->heeft_waarde_) this->terug_(id, this->cap_, this->waarde_);
      if (this->soort_ == "update" && !this->bereikbaar_.empty()) this->terug_(id, "available", this->bereikbaar_);
    }
  }
  /// Een voor een: het volgende abonnement pas na antwoord op het vorige.
  void abonneer_(uint32_t nu) {
    this->gevraagd_ = nu;
    if (this->nr_ >= this->ids_.size()) return;
    this->stuur_("42" + this->ns_ + "," + std::to_string(this->nr_) + "[\"subscribe\",\"" + URI + this->ids_[this->nr_] + "\"]");
  }
  static bool goede_ns_(const std::string &s) {
    return s.size() > 1 && s.size() <= 40 && s[0] == '/' &&
           std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isalnum(c) || c == '/' || c == '-' || c == '_'; });
  }

  const std::string URI = "homey:device:";
  Stuur stuur_;
  Terug terug_;
  Fase fase_ = Fase::UIT;
  std::string sleutel_, ns_;
  std::vector<std::string> ids_;
  size_t nr_ = 0;  // het abonnement waar we op wachten
  uint32_t gehoord_ = 0, gepingd_ = 0, gevraagd_ = 0;

  // Het bericht dat nu binnenkomt
  Lezer lezer_{[](const Pad &, const std::string &) {}, true};
  std::string kop_, uri_, soort_, cap_, waarde_, nieuwe_ns_, bereikbaar_;
  bool json_ = false, fout_ = false, heeft_waarde_ = false;
};

}  // namespace esphome::homey
