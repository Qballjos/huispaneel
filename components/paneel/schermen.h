#pragma once
// Tekent Lampen, Klimaat, Moods, Welterusten en het rookalarm met LVGL, volgens voorbeeld/index.html.
// Wat een veeg of tik doet staat in bediening.h; hier staat alleen hoe het eruitziet.
#include <string>
#include "lvgl.h"
#include "bediening.h"
#include "rand.h"

namespace paneel {

inline Bediening bediening;

struct Middelen {
  const lv_font_t *klein, *gewoon, *vet, *titel, *klok, *groot;
  const void *huis, *thermometer, *aan, *lamp, *ster, *maan_groot, *maan, *vlam_groot, *vlam, *uit, *terug, *bg_lampen, *bg_kleur;
};

class Schermen {
 public:
  void begin(lv_obj_t *pagina, lv_obj_t *rand, const Middelen &m) {
    this->p_ = pagina;
    this->rand_ = rand;
    this->m_ = m;
  }

  /// Vaak aanroepen: bouwt alleen opnieuw op als er iets zichtbaars veranderde.
  void teken(bool verbonden) {
    const Bediening &b = bediening;
    this->verbonden_ = verbonden;
    const std::string beeld = this->beschrijf_();
    if (beeld != this->vorig_) {
      this->vorig_ = beeld;
      lv_obj_clean(this->p_);
      this->cijfer_ = this->bij_ = nullptr;
      this->bollen_.fill(nullptr);
      this->bouw_();
    }
    if (b.sleept()) this->zet_getal_();
    if (const int i = b.bol_vast(); i >= 0 && this->bollen_[i])
      for (auto &bol : b.bollen())
        if (bol.lamp == i) {
          lv_obj_set_pos(this->bollen_[i], bol.x - 23, bol.y - 23);
          this->kleur_bol_(this->bollen_[i], bol);
        }
    this->zet_rand_();
  }
  void vergeet() { this->vorig_.clear(); }

 protected:
  using Lijst = std::vector<Bol>;

  // Alles wat het beeld bepaalt, als tekst. Tijdens slepen telt de stand niet mee: die wordt apart bijgewerkt.
  std::string beschrijf_() const {
    const Bediening &b = bediening;
    char s[64];
    if (b.rook()) return "rook";
    std::snprintf(s, sizeof(s), "%d.%d.%d.%d.%d|", (int) b.scherm(), b.pagina(), b.sleept(), b.bol_vast(), this->verbonden_);
    std::string r = s + b.melding();
    if (b.sleept()) return r;
    switch (b.scherm()) {
      case Scherm::LAMPEN:
        if (b.pagina() == 0) r += std::to_string(b.groep_dim()) + (b.iets_aan() ? "a" : "u") + (b.lampen_bekend() ? "b" : "o");
        if (b.pagina() == 1 || b.pagina() == 2)
          for (auto &l : b.bollen())
            r += l.lamp == b.bol_vast() ? std::to_string(l.lamp) + ";"
                                        : std::to_string(l.lamp) + "," + std::to_string(l.x) + "," + std::to_string(l.y) + ";";
        if (b.pagina() == 3)
          for (auto &l : b.lampen) r += l.bruikbaar() ? l.brandt() ? 'a' : 'u' : 'o';
        break;
      case Scherm::KLIMAAT:
        std::snprintf(s, sizeof(s), "%d %.1f %.1f %.0f %d", (int) b.stand(), b.doel_nu().value_or(0), b.binnen.value_or(-99),
                      b.vocht.value_or(-1), b.verwarmt);
        r += s;
        break;
      case Scherm::MOODS: r += std::to_string(b.mood()); break;
      default: break;
    }
    return r;
  }

  // Bouwstenen
  lv_obj_t *vlak_(lv_obj_t *ouder, int x, int y, int b, int h, int rond, uint32_t kleur, lv_opa_t dek = LV_OPA_COVER) {
    lv_obj_t *o = lv_obj_create(ouder);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, b, h);
    lv_obj_set_style_radius(o, rond, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(kleur), 0);
    lv_obj_set_style_bg_opa(o, dek, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);  // aanraken loopt via bediening.h
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
  }
  static void verloop_(lv_obj_t *o, uint32_t boven, uint32_t onder) {
    lv_obj_set_style_bg_color(o, lv_color_hex(boven), 0);
    lv_obj_set_style_bg_grad_color(o, lv_color_hex(onder), 0);
    lv_obj_set_style_bg_grad_dir(o, LV_GRAD_DIR_VER, 0);
  }
  lv_obj_t *tekst_(lv_obj_t *ouder, const lv_font_t *font, const char *t, int y, uint32_t kleur = 0xFFFFFF) {
    lv_obj_t *l = lv_label_create(ouder);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(kleur), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
  }
  lv_obj_t *icoon_(lv_obj_t *ouder, const void *src, uint32_t kleur = 0xFFFFFF) {
    lv_obj_t *i = lv_image_create(ouder);
    lv_image_set_src(i, src);
    lv_obj_set_style_image_recolor(i, lv_color_hex(kleur), 0);
    lv_obj_set_style_image_recolor_opa(i, LV_OPA_COVER, 0);
    lv_obj_center(i);
    return i;
  }
  void beeld_(const void *src) {
    lv_obj_t *i = lv_image_create(this->p_);
    lv_image_set_src(i, src);
    lv_obj_set_pos(i, 0, 0);
  }
  void kop_(const void *icoon, const char *t) {
    this->icoon_(this->vlak_(this->p_, 98, 18, 44, 44, 22, 0xFFFFFF, LV_OPA_20), icoon);
    this->tekst_(this->p_, this->m_.vet, t, 67);
  }
  void terug_(uint32_t kleur = 0xFFFFFF) { lv_obj_align(this->icoon_(this->p_, this->m_.terug, kleur), LV_ALIGN_TOP_LEFT, 20, 18); }
  void streepjes_(bool licht = false) {
    const int n = bediening.paginas(), b = (72 - 3 * (n - 1)) / n;
    if (n < 2) return;
    for (int i = 0; i < n; i++) {
      const bool nu = i == bediening.pagina();
      this->vlak_(this->p_, 84 + i * (b + 3), 307, b, 5, 2, licht && !nu ? 0x000000 : 0xFFFFFF, nu ? LV_OPA_COVER : LV_OPA_30);
    }
  }
  void balk_(const char *t) {
    lv_obj_t *b = this->vlak_(this->p_, 24, 270, 192, 32, 16, 0x1F2029);
    lv_obj_center(this->tekst_(b, this->m_.klein, t, 0));
  }

  // Groot getal met een klein teken rechtsboven, samen in het midden
  void getal_(int y) {
    this->cijfer_ = this->tekst_(this->p_, this->m_.groot, "", y);
    this->bij_ = this->tekst_(this->p_, this->m_.klok, "", y);
    this->getal_y_ = y;
    this->zet_getal_();
  }
  void zet_getal_() {
    if (!this->cijfer_) return;
    const Bediening &b = bediening;
    std::string groot, klein;
    if (b.scherm() == Scherm::LAMPEN) {
      groot = std::to_string(b.groep_dim());
      klein = "%";
    } else {
      const int half = (int) std::lround(b.doel_nu().value_or(0) * 2);
      groot = std::to_string(half / 2);
      klein = half % 2 ? "5" : "°";
    }
    if (groot == lv_label_get_text(this->cijfer_) && klein == lv_label_get_text(this->bij_)) return;
    lv_label_set_text(this->cijfer_, groot.c_str());
    lv_label_set_text(this->bij_, klein.c_str());
    lv_obj_update_layout(this->cijfer_);
    const int a = lv_obj_get_width(this->cijfer_), k = lv_obj_get_width(this->bij_);
    lv_obj_align(this->cijfer_, LV_ALIGN_TOP_MID, -(k + 3) / 2, this->getal_y_);
    lv_obj_align(this->bij_, LV_ALIGN_TOP_MID, (a + 3) / 2, this->getal_y_ + 6);
  }

  void bouw_() {
    const Bediening &b = bediening;
    lv_obj_set_style_bg_grad_dir(this->p_, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_bg_color(this->p_, lv_color_black(), 0);
    if (b.rook()) return this->rook_();
    switch (b.scherm()) {
      case Scherm::LAMPEN:
        if (b.pagina() == 0) this->lampen_();
        else if (b.pagina() == 3) this->lijst_();
        else this->bolletjes_();
        break;
      case Scherm::KLIMAAT: this->klimaat_(); break;
      case Scherm::MOODS: this->moods_(); break;
      case Scherm::SLAAP: this->slaap_(); break;
      default: return;
    }
    if (!b.sleept()) {
      if (!this->verbonden_) this->balk_("Geen verbinding met Homey");
      else if (!b.melding().empty()) this->balk_(b.melding().c_str());
    }
  }
  void sleepbeeld_(const char *t) {
    this->vlak_(this->p_, 0, 0, 240, 320, 0, 0x000000, LV_OPA_60);
    this->getal_(106);
    this->tekst_(this->p_, this->m_.vet, t, 202);
  }

  void lampen_() {
    const Bediening &b = bediening;
    const bool aan = b.iets_aan() || b.sleept();
    if (aan) this->beeld_(this->m_.bg_lampen);
    else verloop_(this->p_, 0x3A3A3D, 0x19191B);
    if (b.sleept()) return this->sleepbeeld_("Helderheid");
    this->kop_(this->m_.huis, "Woonkamer");
    this->icoon_(this->vlak_(this->p_, 67, 116, 106, 106, 53, 0xFFFFFF), this->m_.aan, aan ? 0xD5006C : 0x555555);
    const std::string t = !b.lampen_bekend() ? "Onbekend" : aan ? std::to_string(b.groep_dim()) + "%" : "Uit";
    this->tekst_(this->p_, this->m_.vet, t.c_str(), 240);
    this->streepjes_();
  }

  void kleur_bol_(lv_obj_t *o, const Bol &bol) {
    lv_color_t k;
    if (bediening.pagina() == 1) {
      const HS c = kleur(bol.x, bol.y);
      k = lv_color_hsv_to_rgb((uint16_t) (c.h * 359), (uint8_t) (c.s * 100), 100);
    } else {
      const float w = wit(bol.y);
      k = w < 0.5f ? lv_color_mix(lv_color_white(), lv_color_hex(0xCEFEFF), (uint8_t) (w * 510))
                   : lv_color_mix(lv_color_hex(0xFFDB84), lv_color_white(), (uint8_t) ((w - 0.5f) * 510));
    }
    lv_obj_set_style_bg_color(o, k, 0);
  }
  void bolletjes_() {
    static const char *const KORT[] = {"H", "WM", "WL", "TL", "TS", "S"};
    const bool kleuren = bediening.pagina() == 1;
    if (kleuren) this->beeld_(this->m_.bg_kleur);
    else {
      verloop_(this->vlak_(this->p_, 0, 0, 240, 160, 0, 0), 0xCEFEFF, 0xFFFFFF);
      verloop_(this->vlak_(this->p_, 0, 160, 240, 160, 0, 0), 0xFFFFFF, 0xFFDB84);
    }
    this->terug_(0x111111);
    const auto bollen = bediening.bollen();
    for (auto &bol : bollen) {
      lv_obj_t *o = this->vlak_(this->p_, bol.x - 23, bol.y - 23, 46, 46, 23, 0xFFFFFF);
      lv_obj_set_style_border_width(o, 3, 0);
      lv_obj_set_style_border_color(o, lv_color_hex(kleuren ? 0xFFFFFF : 0x3B3D4A), 0);
      lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
      lv_obj_set_style_outline_width(o, 1, 0);
      lv_obj_set_style_outline_color(o, lv_color_black(), 0);
      lv_obj_set_style_outline_opa(o, LV_OPA_30, 0);
      lv_obj_center(this->tekst_(o, this->m_.gewoon, KORT[bol.lamp], 0, 0x111111));
      this->kleur_bol_(o, bol);
      this->bollen_[bol.lamp] = o;
    }
    if (bollen.empty()) {
      lv_obj_t *v = this->vlak_(this->p_, 30, 138, 180, 44, 22, 0x1F2029);
      lv_obj_center(this->tekst_(v, this->m_.gewoon, kleuren ? "Geen kleurlamp aan" : "Geen lamp aan", 0));
    }
    this->streepjes_(true);
  }

  void lijst_() {
    this->terug_();
    this->tekst_(this->p_, this->m_.vet, "Woonkamer", 18);
    for (int i = 0; i < Bediening::LAMPEN; i++) {
      const Lamp &l = bediening.lampen[i];
      lv_obj_t *r = this->vlak_(this->p_, 16, Bediening::RIJ_Y + i * Bediening::RIJ_H + 1, 208, 40, 20, 0x262628);
      lv_obj_align(this->tekst_(r, this->m_.gewoon, l.naam, 0, l.bruikbaar() ? 0xFFFFFF : 0x80818E), LV_ALIGN_LEFT_MID, 14, 0);
      if (!l.bruikbaar()) {
        lv_obj_align(this->tekst_(r, this->m_.klein, "Onbereikbaar", 0, 0x80818E), LV_ALIGN_RIGHT_MID, -12, 0);
        continue;
      }
      lv_obj_t *c = this->vlak_(r, 0, 0, 32, 32, 16, 0x48484B);
      lv_obj_align(c, LV_ALIGN_RIGHT_MID, -4, 0);
      if (l.brandt()) verloop_(c, 0xFB6A50, 0xE6009C);
      this->icoon_(c, this->m_.lamp);
    }
    this->streepjes_();
  }

  void klimaat_() {
    const Bediening &b = bediening;
    const Stand s = b.stand();
    if (s == Stand::VERWARMEN) verloop_(this->p_, 0xFE8700, 0xFF5B00);
    else if (s == Stand::ECO) verloop_(this->p_, 0x3CD168, 0x12A048);
    else verloop_(this->p_, 0x4A4A4D, 0x202022);
    if (b.sleept()) return this->sleepbeeld_("Doeltemperatuur");
    this->kop_(this->m_.thermometer, "Thermostaat");
    if (b.pagina() == 1) {
      if (s == Stand::ONBEKEND) this->tekst_(this->p_, this->m_.gewoon, "Onbereikbaar", 150);
      else {
        this->stand_(41, "Verwarmen", this->m_.vlam, s == Stand::VERWARMEN, 0xFF6F00);
        this->stand_(141, "Uit", this->m_.uit, s == Stand::UIT, 0x333333);
        if (s == Stand::ECO) this->tekst_(this->p_, this->m_.gewoon, "Eco staat aan", 240);
      }
      this->streepjes_();
      return;
    }
    if (s == Stand::VERWARMEN && b.doel_nu()) this->getal_(106);
    else this->tekst_(this->p_, this->m_.klok, s == Stand::ECO ? "Eco" : s == Stand::UIT ? "Uit" : "-", 128);
    if (s == Stand::VERWARMEN && b.binnen && b.doel_nu()) {
      const char *t = b.verwarmt ? "Verwarmt" : *b.binnen >= *b.doel_nu() ? "Op temperatuur" : "";
      this->tekst_(this->p_, this->m_.gewoon, t, 200);
    }
    if (s != Stand::ONBEKEND && b.binnen) {
      std::string t = graden(*b.binnen);
      if (b.vocht) t += "   |   " + std::to_string((int) std::lround(*b.vocht)) + "%";
      this->tekst_(this->p_, this->m_.vet, t.c_str(), 236);
    }
    this->streepjes_();
  }
  void stand_(int x, const char *t, const void *icoon, bool nu, uint32_t kleur) {
    this->icoon_(this->vlak_(this->p_, x, 128, 58, 58, 29, 0xFFFFFF, nu ? LV_OPA_COVER : LV_OPA_20), icoon, nu ? kleur : 0xFFFFFF);
    lv_obj_align(this->tekst_(this->p_, this->m_.gewoon, t, 0), LV_ALIGN_TOP_MID, x + 29 - 120, 194);
  }

  void moods_() {
    struct M { const char *naam; uint32_t boven, onder, icoon; };
    static const M MOODS[] = {{"Standaard", 0xFB6A50, 0xE6009C, 0xFFFFFF},   {"Warm licht", 0xFEA200, 0xFE6A00, 0xFFFFFF},
                              {"Film / serie", 0xC501E8, 0x2A0645, 0xFFFFFF}, {"Eten", 0xFEEE8B, 0xFED97F, 0x1A1A1A},
                              {"Ontspannen", 0x00B2FF, 0x0060FF, 0xFFFFFF},   {"Gamen", 0x00FECE, 0x00FE4A, 0x1A1A1A}};
    this->terug_();
    this->tekst_(this->p_, this->m_.vet, "Moods", 18);
    for (int i = 0; i < Bediening::N_MOODS; i++) {
      const int x = Bediening::MOOD_X + i % 3 * Bediening::MOOD_B, y = Bediening::MOOD_Y + i / 3 * Bediening::MOOD_H;
      lv_obj_t *c = this->vlak_(this->p_, x + 8, y + 6, 56, 56, 28, 0);
      verloop_(c, MOODS[i].boven, MOODS[i].onder);
      this->icoon_(c, this->m_.ster, MOODS[i].icoon);
      if (i == bediening.mood()) {
        lv_obj_set_style_outline_width(c, 3, 0);
        lv_obj_set_style_outline_pad(c, 3, 0);
        lv_obj_set_style_outline_color(c, lv_color_white(), 0);
        lv_obj_set_style_outline_opa(c, LV_OPA_COVER, 0);
      }
      lv_obj_align(this->tekst_(this->p_, this->m_.klein, MOODS[i].naam, 0), LV_ALIGN_TOP_MID, x + 36 - 120, y + 68);
    }
    lv_obj_t *k = this->vlak_(this->p_, 16, 242, 208, 46, 23, 0x262628);
    lv_obj_align(this->icoon_(k, this->m_.maan, 0xFFB300), LV_ALIGN_CENTER, -58, 0);
    lv_obj_align(this->tekst_(k, this->m_.vet, "Welterusten", 0), LV_ALIGN_CENTER, 14, 0);
  }

  void slaap_() {
    verloop_(this->p_, 0x0C0E18, 0x16203A);
    lv_obj_align(this->icoon_(this->p_, this->m_.maan_groot, 0xFFB300), LV_ALIGN_TOP_MID, 0, 26);
    this->tekst_(this->p_, this->m_.titel, "Welterusten?", 94);
    this->tekst_(this->p_, this->m_.gewoon, "Alle lampen uit,\nbehalve de logeerkamer.", 134);
    lv_obj_t *ja = this->vlak_(this->p_, 36, 191, 168, 50, 25, 0xFFFFFF);
    lv_obj_center(this->tekst_(ja, this->m_.vet, "Ja, start", 0, 0x111111));
    lv_obj_t *nee = this->vlak_(this->p_, 60, 252, 120, 44, 22, 0xFFFFFF, LV_OPA_20);
    lv_obj_center(this->tekst_(nee, this->m_.gewoon, "Terug", 0));
  }

  void rook_() {
    verloop_(this->p_, 0xFF2A2A, 0xB80010);
    lv_obj_align(this->icoon_(this->p_, this->m_.vlam_groot), LV_ALIGN_TOP_MID, 0, 50);
    this->tekst_(this->p_, this->m_.klok, "Rook!", 138);
    this->tekst_(this->p_, this->m_.vet, "Rookmelder in de\nstudeerkamer", 196);
    this->tekst_(this->p_, this->m_.klein, "Tik om 2 minuten te verbergen", 270);
  }

  void zet_rand_() {
    const Bediening &b = bediening;
    Rand r;
    if (b.rook()) r = {Rand::RING, 0, 1, 0xFFFFFF};
    else if (b.scherm() == Scherm::LAMPEN && b.pagina() == 0) r = {Rand::RING, 0, b.groep_dim() / 100.0f, 0xFFFFFF};
    else if (b.scherm() == Scherm::KLIMAAT) {
      r = {Rand::STREEPJES, 0, 0, 0xFFFFFF};
      if (b.stand() == Stand::VERWARMEN && b.doel_nu() && b.binnen) {
        const float a = std::clamp((*b.doel_nu() - 10) / 15, 0.0f, 1.0f), c = std::clamp((*b.binnen - 10) / 15, 0.0f, 1.0f);
        r.van = std::min(a, c);
        r.tot = std::max(a, c);
      }
    }
    zet_rand(this->rand_, r);
  }

  lv_obj_t *p_ = nullptr, *rand_ = nullptr, *cijfer_ = nullptr, *bij_ = nullptr;
  std::array<lv_obj_t *, Bediening::LAMPEN> bollen_{};
  int getal_y_ = 0;
  Middelen m_{};
  bool verbonden_ = true;
  std::string vorig_;
};

inline Schermen schermen;

}  // namespace paneel
