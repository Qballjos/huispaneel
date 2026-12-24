#pragma once
// Leest JSON in kleine stukjes, los van ESPHome zodat het op de computer te testen is.
#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>

namespace esphome::homey {

constexpr size_t DIEP = 5;  // zo diep zitten de standen die een thermostaat kent
using Pad = std::array<std::string, DIEP>;  // sleutels van buiten naar binnen; ongebruikt is leeg

/// Leest JSON in stukjes en meldt losse waarden tot DIEP niveaus diep. Lijsten slaat hij over,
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
          for (size_t i = this->diep_; i < DIEP; i++) this->pad_[i].clear();
          if (this->diep_ >= 1 && this->diep_ <= DIEP) this->pad_[this->diep_ - 1] = this->tekst_;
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
        if (this->diep_ <= DIEP) {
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
        this->sleutel_ = !(this->diep_ >= 1 && this->diep_ <= DIEP && this->nr_[this->diep_ - 1] >= 0);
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
    for (size_t i = this->diep_; i < DIEP; i++) this->pad_[i].clear();
    const int n = this->nr_[this->diep_ - 1];
    this->pad_[this->diep_ - 1] = n < 0 ? "" : std::to_string(n);
  }
  void erbij_(char c) { if (this->tekst_.size() < MAX) this->tekst_ += c; }
  void einde_() {  // getal, true, false of null loopt door tot een komma of haakje
    if (!this->tekst_.empty()) this->meld_();
    this->tekst_.clear();
  }
  void meld_() {
    if (!this->lijst_ && this->diep_ >= 1 && this->diep_ <= DIEP) this->terug_(this->pad_, this->tekst_);
  }

  Terug terug_;
  Pad pad_;
  std::string tekst_;
  size_t diep_ = 0, lijst_ = 0;
  std::array<int, DIEP> nr_{};  // volgnummer in een lijst, -1 in een object
  bool met_lijsten_;
  bool in_tekst_ = false, escape_ = false, sleutel_ = false, begonnen_ = false, kapot_ = false;
};

}  // namespace esphome::homey
