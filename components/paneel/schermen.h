#pragma once
// Tekent alle schermen behalve het startscherm met LVGL, volgens voorbeeld/index.html.
// Namen van ruimtes, apparaten, moods en flows komen altijd uit Homey.
// Wat een veeg of tik doet staat in bediening.h; hier staat alleen hoe het eruitziet.
#include <string>
#include "lvgl.h"
#include "src/image/lv_image_decoder_private.h"  // versie van LVGL ligt vast via ESPHome
#include "achtergrond.h"
#include "bediening.h"
#include "rand.h"
#if __has_include("esphome/components/homey/hoes.h")
#include "esphome/components/homey/hoes.h"
#else
#include "hoes.h"  // in de simulatie
#endif

namespace paneel {

inline Bediening bediening;

struct Middelen {
  const lv_font_t *klein, *gewoon, *vet, *titel, *klok, *groot;
  const void *huis, *thermometer, *aan, *lamp, *ster, *maan_groot, *maan, *vlam_groot, *vlam, *blad, *uit, *terug,
      *noot, *vorig, *volgend, *speel, *pauze, *kruis, *klok_icoon, *vink, *start, *zon, *zon_klein, *omhoog, *omlaag, *stop, *koel;
  const void *weer_groot[6], *weer_klein[6];  // volgorde van Weerbeeld
  int (*uur_van)(uint32_t);                   // tijdstip naar het uur in Nederland
  int (*dag_van)(uint32_t);                   // en naar de dag, 0 is zondag
};

/// Een plaatje dat LVGL regel voor regel opvraagt en die wij dan uitrekenen. Voor LVGL is het een gewoon plaatje.
class Achtergrond {
 public:
  explicit Achtergrond(uint16_t (*punt)(int, int), int breed = (int) BREED, int hoog = (int) HOOG) : punt_(punt) {
    this->plaatje_.header.magic = LV_IMAGE_HEADER_MAGIC;
    this->plaatje_.header.cf = LV_COLOR_FORMAT_RGB565;
    this->plaatje_.header.w = breed;
    this->plaatje_.header.h = hoog;
    this->plaatje_.data = (const uint8_t *) this;  // LVGL weigert een plaatje zonder gegevens; hier leest niemand
    lv_image_decoder_t *d = lv_image_decoder_create();
    d->name = "ACHTERGROND";
    d->user_data = this;
    d->info_cb = [](lv_image_decoder_t *d, lv_image_decoder_dsc_t *dsc, lv_image_header_t *kop) {
      auto *a = (Achtergrond *) d->user_data;
      if (dsc->src != &a->plaatje_) return LV_RESULT_INVALID;
      *kop = a->plaatje_.header;
      return LV_RESULT_OK;
    };
    d->open_cb = [](lv_image_decoder_t *, lv_image_decoder_dsc_t *) { return LV_RESULT_OK; };
    d->get_area_cb = [](lv_image_decoder_t *d, lv_image_decoder_dsc_t *dsc, const lv_area_t *vol, lv_area_t *deel) {
      static uint16_t regel[(int) BREED];
      static lv_draw_buf_t buf;
      const int breed = lv_area_get_width(vol);
      if (deel->y1 == LV_COORD_MIN) {  // eerste regel
        *deel = *vol;
        lv_draw_buf_init(&buf, breed, 1, LV_COLOR_FORMAT_RGB565, breed * 2, regel, sizeof(regel));
        dsc->decoded = &buf;
      } else {
        deel->y1++;
      }
      deel->y2 = deel->y1;
      if (deel->y1 > vol->y2) return LV_RESULT_INVALID;  // klaar
      for (int i = 0; i < breed; i++) regel[i] = ((Achtergrond *) d->user_data)->punt_(vol->x1 + i, deel->y1);
      return LV_RESULT_OK;
    };
  }
  const void *src() const { return &this->plaatje_; }

 protected:
  uint16_t (*punt_)(int, int);
  lv_image_dsc_t plaatje_{};
};

class Schermen {
 public:
  void begin(lv_obj_t *pagina, lv_obj_t *rand, const Middelen &m) {
    this->p_ = pagina;
    this->rand_ = rand;
    this->m_ = m;
  }

  /// De albumhoes, of leeg als er geen is.
  void zet_hoes(std::shared_ptr<esphome::homey::Hoes> h) {
    hoes_ = std::move(h);
    this->vergeet();
  }

  /// Vaak aanroepen: bouwt alleen opnieuw op als er iets zichtbaars veranderde.
  void teken(bool verbonden) {
    const Bediening &b = bediening;
    this->verbonden_ = verbonden;
    const std::string beeld = this->beschrijf_();
    if (beeld != this->vorig_) {
      this->vorig_ = beeld;
      lv_obj_clean(this->p_);
      this->cijfer_ = this->bij_ = this->tijd_ = this->voortgang_ = this->voorbij_ = this->lengte_ = nullptr;
      this->bollen_.fill(nullptr);
      this->bouw_();
    }
    if (b.sleept()) this->zet_getal_();
    if (this->tijd_) this->zet_tijd_();
    if (this->lengte_) this->zet_nummer_();
    if (this->voortgang_) lv_label_set_text(this->voortgang_, (std::to_string(std::max(0, b.voortgang)) + "%").c_str());
    if (const int i = b.bol_vast(); i >= 0 && i < (int) this->bollen_.size() && this->bollen_[i])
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
    if (b.timer_klaar()) return "timer klaar";
    std::snprintf(s, sizeof(s), "%d.%d.%d.%d.%d|", (int) b.scherm(), b.pagina(), b.sleept(), b.bol_vast(), this->verbonden_);
    std::string r = s + b.melding() + b.ruimte();
    if (b.sleept()) return r;
    switch (b.scherm()) {
      case Scherm::LAMPEN:
        if (b.blad() == Blad::KNOP) r += std::to_string(b.groep_dim()) + (b.iets_aan() ? "a" : "u") + (b.lampen_bekend() ? "b" : "o");
        if (b.blad() == Blad::KLEUR || b.blad() == Blad::WIT)
          for (auto &l : b.bollen())
            r += l.lamp == b.bol_vast() ? std::to_string(l.lamp) + ";"
                                        : std::to_string(l.lamp) + "," + std::to_string(l.x) + "," + std::to_string(l.y) + ";";
        for (auto &l : b.lampen) r += !l.zichtbaar ? 'x' : b.blad() != Blad::LIJST ? '.' : l.bruikbaar() ? l.brandt() ? 'a' : 'u' : 'o';
        break;
      case Scherm::KLIMAAT:
        std::snprintf(s, sizeof(s), "%d %.1f %.1f %.0f %d%d", (int) b.stand(), b.doel_nu().value_or(0), b.binnen.value_or(-99),
                      b.vocht.value_or(-1), b.verwarmt, b.koelt);
        r += s;
        for (Stand k : b.standen()) r += (char) ('a' + (int) k);
        break;
      case Scherm::ZONWERING:
        r += std::to_string(b.zon_stand().value_or(-1)) + (b.zon_kan(Ding::RICHTING) ? "s" : "");
        for (auto &z : b.zonwering) r += !z.zichtbaar ? "x" : !z.bereikbaar ? "o" : std::to_string((int) z.open.v.value_or(-1)) + ";";
        break;
      case Scherm::MELDERS:
        for (auto &m : b.melders) r += (m.weg ? "w" : m.leeg() ? "l" : "g") + std::to_string((int) m.batterij.value_or(-1)) + ";";
        break;
      case Scherm::LICHT: r += std::to_string((int) b.licht_keuze) + volt_(); break;
      case Scherm::MOODS:
        r += std::to_string(b.mood()) + (b.inhoud().slaap ? "s" : "");
        for (auto &m : b.inhoud().moods) r += m.naam + ";";
        break;
      case Scherm::SLAAP: r += b.inhoud().slaap.naam; break;
      case Scherm::FLOWS:
        r += std::to_string(b.flow_gestart());
        for (int i : b.zicht_flows()) r += b.inhoud().flows[i].naam + ";";
        break;
      case Scherm::PANEEL: r += b.update_versie + std::to_string((int) b.licht_keuze) + melders_kort_(); break;
      case Scherm::RUIMTE:
        r += b.zoekt() + (b.inhoud().recht ? "" : "!") + (b.heeft_inhoud() ? "" : "?");
        for (auto &x : b.inhoud().ruimtes) r += x.naam + ";";
        break;
      case Scherm::KEUZE:
        for (auto *g : b.vinkpagina().rijen) r += g->naam + (b.aangevinkt(*g) ? "+" : "-");
        break;
      case Scherm::MUZIEK:
        r += std::to_string(b.volume_nu()) + (b.speaker() ? b.speelt() ? "s" : "p" : "o") + b.nummer + "|" + b.artiest;
        if (b.verstreken()) r += "|" + std::to_string(b.duur());
        break;
      case Scherm::WEER:
        r += b.weer.tekst + std::to_string((int) b.weer.beeld) + std::to_string(b.weer.nacht) + graden(b.weer.temp.value_or(-99));
        for (auto &u : b.weer.uren) r += std::to_string(u.tijd) + graden(u.temp.value_or(-99)) + std::to_string((int) u.beeld);
        for (auto &d : b.weer.dagen) r += std::to_string(d.tijd) + graden(d.min.value_or(-99)) + graden(d.max.value_or(-99)) + std::to_string((int) d.beeld);
        break;
      case Scherm::TIMER: r += std::to_string(b.timer_min()) + (b.timer_loopt() ? "l" : "s"); break;
      case Scherm::UPDATE: r += b.update_versie + (b.voortgang >= 0 ? "b" : "w"); break;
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
  /// Tekst die nooit breder wordt dan b; wat niet past eindigt op puntjes.
  lv_obj_t *smal_(lv_obj_t *l, int b = 200) {
    lv_obj_set_width(l, b);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(l, lv_font_get_line_height(lv_obj_get_style_text_font(l, LV_PART_MAIN)) + 1);
    return l;
  }
  /// Een regel van een lijst met tekst links. Geeft de regel terug, voor wat er rechts komt.
  lv_obj_t *rij_(int i, const char *t, int plaats = 148, uint32_t kleur = 0xFFFFFF) {
    lv_obj_t *r = this->vlak_(this->p_, 16, Bediening::RIJ_Y + i * Bediening::RIJ_H, 208, 42, 21, 0x262628);
    lv_obj_t *l = this->smal_(this->tekst_(r, this->m_.gewoon, t, 0, kleur), plaats);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 16, 0);
    return r;
  }
  void lijstkop_(const char *t) {
    this->terug_();
    this->smal_(this->tekst_(this->p_, this->m_.vet, t, 20), 140);
  }
  void uitleg_(const char *t, int y = 130) { this->tekst_(this->p_, this->m_.gewoon, t, y, 0xB9B9BE); }
  void beeld_(const Achtergrond &a, int x = 0, int y = 0) {
    lv_obj_t *i = lv_image_create(this->p_);
    lv_image_set_src(i, a.src());
    lv_obj_set_pos(i, x, y);
  }
  void kop_(const void *icoon, const char *t) {
    this->terug_();
    this->icoon_(this->vlak_(this->p_, 98, 18, 44, 44, 22, 0xFFFFFF, LV_OPA_20), icoon);
    this->smal_(this->tekst_(this->p_, this->m_.vet, t, 67));
  }
  void terug_(uint32_t kleur = 0xFFFFFF) { lv_obj_align(this->icoon_(this->p_, this->m_.terug, kleur), LV_ALIGN_TOP_LEFT, 20, 18); }
  void streepjes_(bool licht = false) {
    const int n = bediening.paginas(), tussen = n > 9 ? 1 : 3, b = std::max(1, (72 - tussen * (n - 1)) / n);
    if (n < 2) return;
    for (int i = 0; i < n; i++) {
      const bool nu = i == bediening.pagina();
      this->vlak_(this->p_, 84 + i * (b + tussen), 307, b, 5, 2, licht && !nu ? 0x000000 : 0xFFFFFF, nu ? LV_OPA_COVER : LV_OPA_30);
    }
  }
  void balk_(const char *t) {
    lv_obj_t *b = this->vlak_(this->p_, 24, bediening.scherm() == Scherm::UPDATE ? 18 : 270, 192, 32, 16, 0x1F2029);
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
    } else if (b.scherm() == Scherm::ZONWERING) {
      groot = std::to_string(b.zon_stand().value_or(0));
      klein = "%";
    } else if (b.scherm() == Scherm::MUZIEK) {
      groot = std::to_string(b.volume_nu());
      klein = "%";
    } else if (b.scherm() == Scherm::TIMER) {
      groot = std::to_string(b.timer_min());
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
    if (b.timer_klaar()) return this->timer_klaar_();
    switch (b.scherm()) {
      case Scherm::LAMPEN:
        if (b.blad() == Blad::KNOP) this->lampen_();
        else if (b.blad() == Blad::LIJST) this->lijst_();
        else this->bolletjes_();
        break;
      case Scherm::KLIMAAT: this->klimaat_(); break;
      case Scherm::ZONWERING: this->zonwering_(); break;
      case Scherm::MELDERS: this->melders_(); break;
      case Scherm::LICHT: this->licht_(); break;
      case Scherm::MOODS: this->moods_(); break;
      case Scherm::SLAAP: this->slaap_(); break;
      case Scherm::MUZIEK: this->muziek_(); break;
      case Scherm::WEER: this->weer_(); break;
      case Scherm::TIMER: this->timer_(); break;
      case Scherm::UPDATE: this->update_(); break;
      case Scherm::FLOWS: this->flows_(); break;
      case Scherm::PANEEL: this->paneel_(); break;
      case Scherm::RUIMTE: this->ruimte_(); break;
      case Scherm::KEUZE: this->keuze_(); break;
      case Scherm::OPNIEUW: this->opnieuw_(); break;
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
    if (aan) {
      static const Achtergrond PORTAL(punt_lampen);
      this->beeld_(PORTAL);
    } else {
      verloop_(this->p_, 0x3A3A3D, 0x19191B);
    }
    if (b.sleept()) return this->sleepbeeld_("Helderheid");
    this->kop_(this->m_.huis, b.ruimte().empty() ? "Lampen" : b.ruimte().c_str());
    if (!b.heeft(Scherm::LAMPEN)) return this->uitleg_("Geen lampen\nin deze ruimte", 150);
    this->icoon_(this->vlak_(this->p_, 67, 116, 106, 106, 53, 0xFFFFFF), this->m_.aan, aan ? 0xD5006C : 0x555555);
    const std::string t = !b.lampen_bekend() ? "Onbekend" : aan ? std::to_string(b.groep_dim()) + "%" : "Uit";
    this->tekst_(this->p_, this->m_.vet, t.c_str(), 240);
    this->streepjes_();
  }

  void kleur_bol_(lv_obj_t *o, const Bol &bol) {
    lv_color_t k;
    if (bediening.blad() == Blad::KLEUR) {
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
    const bool kleuren = bediening.blad() == Blad::KLEUR;
    if (kleuren) {
      static const Achtergrond KLEURVELD(punt_kleurveld);
      this->beeld_(KLEURVELD);
    } else {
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
      lv_obj_center(this->tekst_(o, this->m_.gewoon, bediening.lampen[bol.lamp].kort.c_str(), 0, 0x111111));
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
    const Bediening &b = bediening;
    this->terug_();
    this->smal_(this->tekst_(this->p_, this->m_.vet, b.ruimte().c_str(), 18), 140);
    int plek = 0;
    for (int i : b.op_pagina(b.zicht_lampen(), Bediening::LAMP_N, b.lijst_pagina())) {
      const Lamp &l = b.lampen[i];
      lv_obj_t *r = this->vlak_(this->p_, 16, Bediening::LAMP_Y + plek++ * Bediening::LAMP_H + 1, 208, 40, 20, 0x262628);
      lv_obj_t *t = this->smal_(this->tekst_(r, this->m_.gewoon, l.naam.c_str(), 0, l.bruikbaar() ? 0xFFFFFF : 0x80818E), l.bruikbaar() ? 150 : 128);
      lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_LEFT, 0);
      lv_obj_align(t, LV_ALIGN_LEFT_MID, 14, 0);
      if (!l.bruikbaar()) {
        lv_obj_align(this->tekst_(r, this->m_.klein, "Offline", 0, 0x80818E), LV_ALIGN_RIGHT_MID, -12, 0);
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
    if (s == Stand::VERWARMEN || s == Stand::AAN) verloop_(this->p_, 0xFE8700, 0xFF5B00);
    else if (s == Stand::KOELEN) verloop_(this->p_, 0x2EA3FF, 0x0060FF);
    else if (s == Stand::AUTO) verloop_(this->p_, 0x8A4BE0, 0x4A2AA8);
    else if (s == Stand::ECO) verloop_(this->p_, 0x3CD168, 0x12A048);
    else verloop_(this->p_, 0x4A4A4D, 0x202022);
    if (b.sleept()) return this->sleepbeeld_("Doeltemperatuur");
    this->kop_(this->m_.thermometer, "Thermostaat");
    if (!b.heeft(Scherm::KLIMAAT)) {
      this->uitleg_("Geen thermostaat\nin deze ruimte");
      if (b.binnen) this->tekst_(this->p_, this->m_.vet, graden(*b.binnen).c_str(), 236);
      return;
    }
    if (b.pagina() == 1) {
      if (s == Stand::ONBEKEND) this->tekst_(this->p_, this->m_.gewoon, "Onbereikbaar", 150);
      else {
        const auto keus = b.standen();
        for (int i = 0; i < (int) keus.size(); i++) {
          const auto [naam, icoon, kleur] = this->stand_van_(keus[i]);
          this->knop_(knop_plek(i, (int) keus.size()), naam, icoon, s == keus[i], kleur);
        }
      }
      this->streepjes_();
      return;
    }
    if (b.instelbaar()) this->getal_(106);
    else this->tekst_(this->p_, this->m_.klok, s == Stand::ONBEKEND ? "-" : this->stand_van_(s).naam, 128);
    if (b.instelbaar() && b.binnen) {
      // Of hij nu echt werkt meldt alleen Nest; Homey heeft daar geen vaste melding voor.
      const char *t = b.verwarmt ? "Verwarmt" : b.koelt ? "Koelt"
                      : s == Stand::KOELEN ? *b.binnen <= *b.doel_nu() ? "Op temperatuur" : ""
                      : s == Stand::VERWARMEN && *b.binnen >= *b.doel_nu() ? "Op temperatuur" : "";
      this->tekst_(this->p_, this->m_.gewoon, t, 200);
    }
    if (s != Stand::ONBEKEND && b.binnen) {
      std::string t = graden(*b.binnen);
      if (b.vocht) t += "   |   " + std::to_string((int) std::lround(*b.vocht)) + "%";
      this->tekst_(this->p_, this->m_.vet, t.c_str(), 236);
    }
    this->streepjes_();
  }
  struct Standbeeld { const char *naam; const void *icoon; uint32_t kleur; };
  Standbeeld stand_van_(Stand s) const {
    switch (s) {
      case Stand::VERWARMEN: return {"Verwarmen", this->m_.vlam, 0xFF6F00};
      case Stand::KOELEN: return {"Koelen", this->m_.koel, 0x0060FF};
      case Stand::AUTO: return {"Auto", this->m_.thermometer, 0x6A3AC8};
      case Stand::AAN: return {"Aan", this->m_.uit, 0xFF6F00};
      case Stand::ECO: return {"Eco", this->m_.blad, 0x1FAE52};
      default: return {"Uit", this->m_.uit, 0x333333};
    }
  }
  void knop_(Plek p, const char *t, const void *icoon, bool nu, uint32_t kleur) {
    this->icoon_(this->vlak_(this->p_, p.x, p.y, 58, 58, 29, 0xFFFFFF, nu ? LV_OPA_COVER : LV_OPA_20), icoon, nu ? kleur : 0xFFFFFF);
    lv_obj_align(this->tekst_(this->p_, this->m_.gewoon, t, 0), LV_ALIGN_TOP_MID, p.x + 29 - 120, p.y + 64);
  }

  static std::string open_(std::optional<int> v) { return !v ? "Onbekend" : *v <= 0 ? "Dicht" : *v >= 100 ? "Open" : std::to_string(*v) + "%"; }
  void zonwering_() {
    const Bediening &b = bediening;
    if (b.pagina() > 0) return this->zonlijst_();
    verloop_(this->p_, 0x12B5B0, 0x0A5E78);
    if (b.sleept()) return this->sleepbeeld_("Open");
    this->kop_(this->m_.zon, "Zonwering");
    if (!b.heeft(Scherm::ZONWERING)) return this->uitleg_("Geen zonwering\nin deze ruimte", 150);
    if (!b.zon_kan()) return (void) this->tekst_(this->p_, this->m_.gewoon, "Onbereikbaar", 150);
    const auto v = b.zon_stand();
    const bool stop = b.zon_kan(Ding::RICHTING);  // volgorde hoort bij tik_ in bediening.h
    const int n = stop ? 3 : 2;
    this->knop_(knop_plek(0, n), "Open", this->m_.omhoog, v == 100, 0x0A7E90);
    if (stop) this->knop_(knop_plek(1, n), "Stop", this->m_.stop, false, 0);
    this->knop_(knop_plek(n - 1, n), "Dicht", this->m_.omlaag, v == 0, 0x0A7E90);
    this->tekst_(this->p_, this->m_.vet, open_(v).c_str(), 240);
    this->streepjes_();
  }
  void zonlijst_() {
    const Bediening &b = bediening;
    this->terug_();
    this->smal_(this->tekst_(this->p_, this->m_.vet, "Zonwering", 18), 140);
    int plek = 0;
    for (int i : b.op_pagina(b.zicht_zon(), Bediening::LAMP_N, b.pagina() - 1)) {
      const Zon &z = b.zonwering[i];
      const std::optional<int> v = z.open.v ? std::optional<int>((int) std::lround(*z.open.v)) : std::nullopt;
      lv_obj_t *r = this->vlak_(this->p_, 16, Bediening::LAMP_Y + plek++ * Bediening::LAMP_H + 1, 208, 40, 20, 0x262628);
      const bool half = v && *v > 0 && *v < 100;  // helemaal open of dicht zie je al aan het rondje
      lv_obj_t *t = this->smal_(this->tekst_(r, this->m_.gewoon, z.naam.c_str(), 0, z.bruikbaar() ? 0xFFFFFF : 0x80818E), !z.bruikbaar() ? 128 : half ? 118 : 150);
      lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_LEFT, 0);
      lv_obj_align(t, LV_ALIGN_LEFT_MID, 14, 0);
      if (!z.bruikbaar()) {
        lv_obj_align(this->tekst_(r, this->m_.klein, "Offline", 0, 0x80818E), LV_ALIGN_RIGHT_MID, -12, 0);
        continue;
      }
      if (half) lv_obj_align(this->tekst_(r, this->m_.klein, open_(v).c_str(), 0, 0xB9B9BE), LV_ALIGN_RIGHT_MID, -44, 0);
      lv_obj_t *c = this->vlak_(r, 0, 0, 32, 32, 16, 0x48484B);
      lv_obj_align(c, LV_ALIGN_RIGHT_MID, -4, 0);
      if (v.value_or(0) > 0) verloop_(c, 0x12B5B0, 0x0A7E90);
      this->icoon_(c, this->m_.zon_klein);
    }
    this->streepjes_();
  }

  /// Tekst rechts in een regel van een lijst.
  void rechts_(lv_obj_t *rij, const char *t, uint32_t kleur) {
    lv_obj_t *l = this->smal_(this->tekst_(rij, this->m_.klein, t, 0, kleur), 86);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(l, LV_ALIGN_RIGHT_MID, -14, 0);
  }
  static std::string melders_kort_() {
    bool leeg = false;
    for (auto &m : bediening.melders) {
      if (m.weg) return "Onbereikbaar";
      leeg |= m.leeg();
    }
    return leeg ? "Bijna leeg" : "";
  }
  void melders_() {
    const Bediening &b = bediening;
    this->lijstkop_("Rookmelders");
    if (b.melders.empty()) this->uitleg_("Homey heeft geen\nrookmelders");
    for (int k = 0; k < Bediening::RIJ_N; k++) {
      const size_t i = b.pagina() * Bediening::RIJ_N + k;
      if (i >= b.melders.size() || i >= b.inhoud().rook.size()) break;
      const Melder &m = b.melders[i];
      const std::string accu = m.batterij ? std::to_string((int) std::lround(*m.batterij)) + "%" : "";
      const std::string t = m.weg ? "Onbereikbaar" : m.leeg() ? accu.empty() ? "Bijna leeg" : "Leeg · " + accu : accu;
      const std::string naam = esphome::homey::meldernaam(b.inhoud().rook[i].naam);
      this->rechts_(this->rij_(k, naam.c_str(), t.empty() ? 180 : t == accu ? 140 : 94), t.c_str(), m.weg || m.leeg() ? 0xFF9F0A : 0xB9B9BE);
    }
    this->streepjes_();
  }

  static constexpr const char *LICHTNAAM[] = {"Automatisch", "Helder", "Zacht"};  // volgorde van Licht
  static std::string volt_() {
    if (!bediening.volt) return "";
    char s[32]{};
    std::snprintf(s, sizeof(s), "Lichtsensor: %.2f V", *bediening.volt);
    std::replace(s, s + sizeof(s), '.', ',');
    return s;
  }
  void licht_() {
    this->lijstkop_("Helderheid");
    for (int k = 0; k < 3; k++) {
      const bool nu = k == (int) bediening.licht_keuze;
      lv_obj_t *c = this->vlak_(this->rij_(k, LICHTNAAM[k]), 171, 5, 32, 32, 16, nu ? 0x1FAE52 : 0x48484B);
      if (nu) this->icoon_(c, this->m_.vink);
    }
    this->uitleg_("Automatisch volgt het licht\nin de kamer.", 210);
    this->tekst_(this->p_, this->m_.klein, volt_().c_str(), 262, 0x999AA3);
  }

  void moods_() {
    struct K { uint32_t boven, onder, icoon; };
    static const K KLEUREN[] = {{0xFB6A50, 0xE6009C, 0xFFFFFF}, {0xFEA200, 0xFE6A00, 0xFFFFFF}, {0xC501E8, 0x2A0645, 0xFFFFFF},
                                {0xFEEE8B, 0xFED97F, 0x1A1A1A}, {0x00B2FF, 0x0060FF, 0xFFFFFF}, {0x00FECE, 0x00FE4A, 0x1A1A1A}};
    const auto &moods = bediening.inhoud().moods;
    const bool slaap = (bool) bediening.inhoud().slaap;
    this->terug_();
    this->tekst_(this->p_, this->m_.vet, "Moods", 18);
    if (moods.empty()) this->uitleg_("Homey heeft geen moods\nvoor deze ruimte");
    for (int k = 0; k < Bediening::MOOD_N; k++) {
      const int i = bediening.pagina() * Bediening::MOOD_N + k;
      if (i >= (int) moods.size()) break;
      const int x = Bediening::MOOD_X + k % 3 * Bediening::MOOD_B, y = Bediening::MOOD_Y + k / 3 * Bediening::MOOD_H;
      const K &kleur = KLEUREN[i % 6];
      lv_obj_t *c = this->vlak_(this->p_, x + 8, y + 6, 56, 56, 28, 0);
      verloop_(c, kleur.boven, kleur.onder);
      this->icoon_(c, this->m_.ster, kleur.icoon);
      if (i == bediening.mood()) {
        lv_obj_set_style_outline_width(c, 3, 0);
        lv_obj_set_style_outline_pad(c, 3, 0);
        lv_obj_set_style_outline_color(c, lv_color_white(), 0);
        lv_obj_set_style_outline_opa(c, LV_OPA_COVER, 0);
      }
      lv_obj_align(this->smal_(this->tekst_(this->p_, this->m_.klein, moods[i].naam.c_str(), 0), 70), LV_ALIGN_TOP_MID, x + 36 - 120, y + 68);
    }
    this->streepjes_();
    if (!slaap) return;
    lv_obj_t *k = this->vlak_(this->p_, 16, 242, 208, 46, 23, 0x262628);
    lv_obj_align(this->icoon_(k, this->m_.maan, 0xFFB300), LV_ALIGN_CENTER, -58, 0);
    lv_obj_align(this->tekst_(k, this->m_.vet, "Welterusten", 0), LV_ALIGN_CENTER, 14, 0);
  }

  void flows_() {
    const auto &flows = bediening.inhoud().flows;
    this->lijstkop_("Flows");
    const auto rijen = bediening.op_pagina(bediening.zicht_flows(), Bediening::RIJ_N, bediening.pagina());
    if (rijen.empty()) this->uitleg_("Geen flows gevonden.\n\nZet ze in Homey in een map\nmet de naam van de ruimte,\nof gebruik er een apparaat\nuit deze ruimte in.", 90);
    for (size_t k = 0; k < rijen.size(); k++) {
      const bool nu = rijen[k] == bediening.flow_gestart();
      lv_obj_t *c = this->vlak_(this->rij_(k, flows[rijen[k]].naam.c_str()), 171, 5, 32, 32, 16, nu ? 0x1FAE52 : 0x48484B);
      this->icoon_(c, nu ? this->m_.vink : this->m_.start);
    }
    this->streepjes_();
  }

  void paneel_() {
    const Bediening &b = bediening;
    this->lijstkop_("Paneel");
    const std::string melders = melders_kort_();
    for (int k = 0; k < Bediening::RIJ_N; k++) {
      const size_t i = b.pagina() * Bediening::RIJ_N + k;
      if (i >= std::size(PANEEL_RIJEN)) break;
      std::string t, rechts;
      uint32_t kleur = 0xB9B9BE;
      switch (PANEEL_RIJEN[i]) {
        case Scherm::RUIMTE:
          t = "Ruimte";
          rechts = b.ruimte().empty() ? "Kiezen" : b.ruimte();
          if (b.ruimte().empty()) kleur = 0xFF9F0A;
          break;
        case Scherm::KEUZE: t = "Wat je ziet"; break;
        case Scherm::LICHT: t = "Helderheid"; rechts = LICHTNAAM[(int) b.licht_keuze]; break;
        case Scherm::MELDERS: t = "Rookmelders"; rechts = melders; kleur = 0xFF9F0A; break;
        case Scherm::UPDATE:
          t = "Bijwerken";
          if (!b.update_versie.empty()) rechts = b.update_versie + " klaar";
          kleur = 0xFF5C8A;
          break;
        default: t = "Opnieuw instellen";
      }
      lv_obj_t *r = this->rij_(k, t.c_str(), rechts.empty() ? 180 : 92);
      if (!rechts.empty()) this->rechts_(r, rechts.c_str(), kleur);
    }
    this->streepjes_();
  }
  void ruimte_() {
    const Bediening &b = bediening;
    const Inhoud &i = b.inhoud();
    this->lijstkop_(b.ruimte().empty() ? "Kies de ruimte" : "Ruimte");
    if (!b.zoekt().empty()) {
      this->smal_(this->tekst_(this->p_, this->m_.vet, b.zoekt().c_str(), 124));
      return this->uitleg_("Even zoeken in Homey", 156);
    }
    if (!i.recht)
      return this->uitleg_("De API-sleutel mag de\nruimtes niet lezen.\n\nMaak in Homey een sleutel\nmet ook het recht op zones\nen kies bij Paneel\nOpnieuw instellen.", 82);
    if (i.ruimtes.empty()) return this->uitleg_(b.heeft_inhoud() ? "Homey heeft nog\ngeen ruimtes" : "Nog geen contact\nmet Homey");
    int plek = 0;
    for (auto &r : b.op_pagina(i.ruimtes, Bediening::RIJ_N, b.pagina())) {
      const int in = std::min(r.diep, 4) * 10;  // inspringen zoals de boom in Homey
      lv_obj_t *o = this->rij_(plek++, r.naam.c_str(), 148 - in);
      lv_obj_align(lv_obj_get_child(o, 0), LV_ALIGN_LEFT_MID, 16 + in, 0);
      if (r.id == i.id) this->icoon_(this->vlak_(o, 171, 5, 32, 32, 16, 0x1FAE52), this->m_.vink);
    }
    this->streepjes_();
  }
  void keuze_() {
    const auto v = bediening.vinkpagina();
    this->lijstkop_(v.kop ? v.kop : "Wat je ziet");
    if (v.rijen.empty()) this->uitleg_("Niets gevonden\nin deze ruimte");
    for (size_t k = 0; k < v.rijen.size(); k++) {
      const bool aan = bediening.aangevinkt(*v.rijen[k]);
      lv_obj_t *c = this->vlak_(this->rij_(k, v.rijen[k]->naam.c_str(), 148, aan ? 0xFFFFFF : 0x80818E), 171, 5, 32, 32, 16, aan ? 0x1FAE52 : 0x48484B);
      if (aan) this->icoon_(c, this->m_.vink);
    }
    this->streepjes_();
  }
  void opnieuw_() {
    this->tekst_(this->p_, this->m_.vet, "Opnieuw instellen?", 34);
    this->uitleg_("Het paneel start opnieuw en\ntoont een QR-code. Vul dan\nje wifi weer in. Homey en de\nsleutel mag je laten staan.", 74);
    lv_obj_center(this->tekst_(this->vlak_(this->p_, 36, 191, 168, 50, 25, 0xFFFFFF), this->m_.vet, "Ja, begin", 0, 0x111111));
    lv_obj_center(this->tekst_(this->vlak_(this->p_, 60, 252, 120, 44, 22, 0xFFFFFF, LV_OPA_20), this->m_.gewoon, "Annuleer", 0));
  }

  void slaap_() {
    verloop_(this->p_, 0x0C0E18, 0x16203A);
    lv_obj_align(this->icoon_(this->p_, this->m_.maan_groot, 0xFFB300), LV_ALIGN_TOP_MID, 0, 26);
    this->tekst_(this->p_, this->m_.titel, "Welterusten?", 94);
    this->tekst_(this->p_, this->m_.gewoon, "Start in Homey de flow", 134);
    this->smal_(this->tekst_(this->p_, this->m_.gewoon, bediening.inhoud().slaap.naam.c_str(), 154));
    lv_obj_t *ja = this->vlak_(this->p_, 36, 191, 168, 50, 25, 0xFFFFFF);
    lv_obj_center(this->tekst_(ja, this->m_.vet, "Ja, start", 0, 0x111111));
    lv_obj_t *nee = this->vlak_(this->p_, 60, 252, 120, 44, 22, 0xFFFFFF, LV_OPA_20);
    lv_obj_center(this->tekst_(nee, this->m_.gewoon, "Annuleer", 0));
  }

  void rook_() {
    verloop_(this->p_, 0xFF2A2A, 0xB80010);
    lv_obj_align(this->icoon_(this->p_, this->m_.vlam_groot), LV_ALIGN_TOP_MID, 0, 50);
    this->tekst_(this->p_, this->m_.klok, "Rook!", 138);
    this->smal_(this->tekst_(this->p_, this->m_.vet, bediening.rook_naam().c_str(), 200), 220);
    this->tekst_(this->p_, this->m_.klein, "Tik om 2 minuten te verbergen", 270);
  }

  static constexpr int HOES = 200;
  static uint16_t punt_hoes_(int x, int y) {
    if (!hoes_) return 0;
    constexpr float R = 18;  // ronde hoeken, op zwart
    const float px = x + 0.5f, py = y + 0.5f;
    const float dx = std::max({R - px, px - (HOES - R), 0.0f}), dy = std::max({R - py, py - (HOES - R), 0.0f});
    const float a = dx > 0 && dy > 0 ? std::clamp(R + 0.5f - std::hypot(dx, dy), 0.0f, 1.0f) : 1;
    const auto k = hoes_->punt(x, y, HOES);
    return punt(x, y, k.r * a, k.g * a, k.b * a);
  }
  static std::string minuten_(int s) {
    char t[16];
    if (s >= 3600) std::snprintf(t, sizeof(t), "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
    else std::snprintf(t, sizeof(t), "%d:%02d", s / 60, s % 60);
    return t;
  }
  void nummer_() {  // hoe ver het nummer is
    const Bediening &b = bediening;
    if (!b.verstreken()) return;
    this->vlak_(this->p_, 68, 287, 104, 4, 2, 0xFFFFFF, LV_OPA_30);
    this->lengte_ = this->vlak_(this->p_, 68, 287, 4, 4, 2, 0xFFFFFF);
    this->voorbij_ = this->tekst_(this->p_, this->m_.klein, "", 0);
    lv_obj_align(this->voorbij_, LV_ALIGN_TOP_RIGHT, -(240 - 60), 281);
    lv_obj_align(this->tekst_(this->p_, this->m_.klein, minuten_(b.duur()).c_str(), 0), LV_ALIGN_TOP_LEFT, 180, 281);
    this->zet_nummer_();
  }
  void zet_nummer_() {
    const auto v = bediening.verstreken();
    if (!v) return;
    const std::string t = minuten_(*v);
    if (t == lv_label_get_text(this->voorbij_)) return;
    lv_label_set_text(this->voorbij_, t.c_str());
    lv_obj_set_width(this->lengte_, std::max(4, 104 * *v / bediening.duur()));
  }
  void hoes_pagina_() {
    const Bediening &b = bediening;
    this->terug_();
    lv_obj_t *a = this->tekst_(this->p_, this->m_.gewoon, b.artiest.c_str(), 22, 0xB9B9BE);
    this->smal_(a, 136);
    if (hoes_) {
      static const Achtergrond BEELD(punt_hoes_, HOES, HOES);
      this->beeld_(BEELD, 20, 50);
    } else {
      lv_obj_t *v = this->vlak_(this->p_, 20, 50, HOES, HOES, 18, 0);
      verloop_(v, 0xA801C6, 0x2A0645);
      this->icoon_(v, this->m_.noot);
    }
    this->smal_(this->tekst_(this->p_, this->m_.vet, b.nummer.empty() ? "Geen muziek" : b.nummer.c_str(), 255));
    this->nummer_();
    this->streepjes_();
  }
  void muziek_() {
    const Bediening &b = bediening;
    if (b.pagina() == 1 && !b.sleept() && b.speaker()) return this->hoes_pagina_();
    verloop_(this->p_, 0xA801C6, 0x2A0645);
    if (b.sleept()) return this->sleepbeeld_("Volume");
    const std::string &speaker = b.inhoud().speaker.naam;
    this->kop_(this->m_.noot, speaker.empty() ? "Muziek" : speaker.c_str());
    if (!b.heeft(Scherm::MUZIEK)) return this->uitleg_("Geen speaker\nin deze ruimte", 150);
    if (!b.speaker()) {
      this->tekst_(this->p_, this->m_.gewoon, "Speaker onbereikbaar", 150);
      return;
    }
    this->icoon_(this->vlak_(this->p_, 78, 112, 84, 84, 42, 0xFFFFFF), b.speelt() ? this->m_.pauze : this->m_.speel, 0x7A0199);
    this->icoon_(this->vlak_(this->p_, 22, 132, 46, 46, 0, 0, LV_OPA_TRANSP), this->m_.vorig);
    this->icoon_(this->vlak_(this->p_, 172, 132, 46, 46, 0, 0, LV_OPA_TRANSP), this->m_.volgend);
    this->smal_(this->tekst_(this->p_, this->m_.vet, b.nummer.empty() ? "Geen muziek" : b.nummer.c_str(), 220));
    this->smal_(this->tekst_(this->p_, this->m_.gewoon, b.artiest.c_str(), 246));
    this->nummer_();
    this->streepjes_();
  }

  void weer_() {
    const Weer &w = bediening.weer;
    if (w.nacht) {
      verloop_(this->p_, 0x0C0E18, 0x16203A);
      static const int16_t STER[][3] = {{30, 60, 1}, {200, 64, 1}, {176, 28, 2}, {60, 170, 1}, {214, 170, 1}, {22, 286, 1}, {120, 292, 2}};
      for (auto &s : STER) this->vlak_(this->p_, s[0], s[1], s[2], s[2], 0, 0xCFD8FF);
    } else {
      verloop_(this->p_, 0x7FA3B2, 0x2F7F9D);
    }
    this->terug_();
    if (!w.temp) {
      this->tekst_(this->p_, this->m_.vet, "Weer", 18);
      this->tekst_(this->p_, this->m_.gewoon, "Nog geen weerbericht", 150);
      return;
    }
    this->streepjes_();
    if (bediening.pagina() == 1) return this->uren_();
    if (bediening.pagina() == 2) return this->dagen_();
    this->tekst_(this->p_, this->m_.vet, w.tekst.c_str(), 52);
    lv_obj_t *i = lv_image_create(this->p_);
    lv_image_set_src(i, this->m_.weer_groot[(int) w.beeld]);
    lv_obj_set_pos(i, 40, 92);
    lv_obj_align(this->tekst_(this->p_, this->m_.klok, (std::to_string((int) std::lround(*w.temp)) + "°").c_str(), 0), LV_ALIGN_TOP_MID, 44, 96);
    this->vlak_(this->p_, 14, 186, 212, 1, 0, 0xFFFFFF, LV_OPA_30);
    for (int k = 0; k < 4; k++) {
      const auto &u = w.uren[k];
      if (!u.temp || !u.tijd) continue;
      const int x = 14 + 53 * k, uur = this->m_.uur_van ? this->m_.uur_van(u.tijd) : 0;
      lv_obj_align(this->tekst_(this->p_, this->m_.klein, (std::to_string(uur) + " uur").c_str(), 0), LV_ALIGN_TOP_MID, x + 26 - 120, 200);
      lv_obj_t *j = lv_image_create(this->p_);
      lv_image_set_src(j, this->m_.weer_klein[(int) uurbeeld_(u.beeld, uur)]);
      lv_obj_set_pos(j, x + 12, 222);
      lv_obj_align(this->tekst_(this->p_, this->m_.gewoon, (std::to_string((int) std::lround(*u.temp)) + "°").c_str(), 0), LV_ALIGN_TOP_MID, x + 26 - 120, 254);
    }
  }

  /// Homey noemt ook een heldere nacht "day".
  static Weerbeeld uurbeeld_(Weerbeeld b, int uur) {
    const bool nacht = bediening.weer.nacht ? uur >= 16 || uur < 8 : uur >= 22 || uur < 6;
    return b == Weerbeeld::ZON && nacht ? Weerbeeld::MAAN : b;
  }
  /// Begin van een regel: tijd links en het weer ernaast.
  void weerregel_(int y, const char *t, Weerbeeld beeld) {
    lv_obj_align(this->tekst_(this->p_, this->m_.gewoon, t, 0), LV_ALIGN_TOP_LEFT, 22, y + 6);
    lv_obj_t *i = lv_image_create(this->p_);
    lv_image_set_src(i, this->m_.weer_klein[(int) beeld]);
    lv_obj_set_pos(i, 78, y);
  }
  void uren_() {
    static const char *const SOORT[] = {"Zon", "Helder", "Half bewolkt", "Bewolkt", "Regen", "Sneeuw"};  // volgorde van Weerbeeld
    this->tekst_(this->p_, this->m_.vet, "Per uur", 18);
    int y = 60;
    for (auto &u : bediening.weer.uren) {
      if (!u.temp || !u.tijd) continue;
      const int uur = this->m_.uur_van ? this->m_.uur_van(u.tijd) : 0;
      const Weerbeeld beeld = uurbeeld_(u.beeld, uur);
      this->weerregel_(y, (std::to_string(uur) + " uur").c_str(), beeld);
      lv_obj_align(this->tekst_(this->p_, this->m_.klein, SOORT[(int) beeld], 0), LV_ALIGN_TOP_LEFT, 114, y + 7);
      lv_obj_align(this->tekst_(this->p_, this->m_.vet, heel_(*u.temp).c_str(), 0), LV_ALIGN_TOP_RIGHT, -20, y + 3);
      y += 47;
    }
  }
  void dagen_() {
    static const char *const DAG[] = {"zo", "ma", "di", "wo", "do", "vr", "za"};
    this->tekst_(this->p_, this->m_.vet, "Per dag", 18);
    float laag = 99, hoog = -99;
    for (auto &d : bediening.weer.dagen)
      if (d.min && d.max) { laag = std::min(laag, *d.min); hoog = std::max(hoog, *d.max); }
    int y = 56;
    for (auto &d : bediening.weer.dagen) {
      if (!d.min || !d.max || !d.tijd) continue;
      this->weerregel_(y, DAG[this->m_.dag_van ? this->m_.dag_van(d.tijd) % 7 : 0], d.beeld);
      lv_obj_align(this->tekst_(this->p_, this->m_.gewoon, heel_(*d.min).c_str(), 0), LV_ALIGN_TOP_RIGHT, -(240 - 142), y + 6);
      lv_obj_align(this->tekst_(this->p_, this->m_.vet, heel_(*d.max).c_str(), 0), LV_ALIGN_TOP_RIGHT, -18, y + 3);
      // Balkje van koudste tot warmste, op de schaal van alle dagen samen
      const float schaal = 36 / std::max(1.0f, hoog - laag);
      this->vlak_(this->p_, 148, y + 12, 40, 4, 2, 0xFFFFFF, LV_OPA_20);
      this->vlak_(this->p_, 148 + (int) ((*d.min - laag) * schaal), y + 12, 4 + (int) std::max(0.0f, (*d.max - *d.min) * schaal), 4, 2, 0xFFFFFF);
      y += 41;
    }
  }
  static std::string heel_(float t) { return std::to_string((int) std::lround(t)) + "°"; }

  void zet_tijd_() {
    const int s = bediening.timer_rest();
    char t[8];
    std::snprintf(t, sizeof(t), "%02d:%02d", s / 60 % 100, s % 60);
    if (std::string(t) != lv_label_get_text(this->tijd_)) lv_label_set_text(this->tijd_, t);
  }
  void timer_() {
    const Bediening &b = bediening;
    if (b.sleept()) return this->sleepbeeld_("Minuten");
    this->terug_();
    this->icoon_(this->vlak_(this->p_, 98, 18, 44, 44, 22, 0x3C3C3E), this->m_.klok_icoon);
    this->tekst_(this->p_, this->m_.vet, (std::to_string(b.timer_min()) + " min").c_str(), 72, 0xFF9F0A);
    this->tijd_ = this->tekst_(this->p_, this->m_.groot, "", 100);
    this->zet_tijd_();
    if (b.timer_loopt()) {
      this->icoon_(this->vlak_(this->p_, 92, 212, 56, 56, 28, 0x2B2B2D), this->m_.kruis);
      return;
    }
    static const char *const SNEL[] = {"5", "10", "25"};
    for (int i = 0; i < 3; i++)
      lv_obj_center(this->tekst_(this->vlak_(this->p_, 34 + 60 * i, 192, 52, 44, 22, 0x2B2B2D), this->m_.gewoon, SNEL[i], 0));
    lv_obj_center(this->tekst_(this->vlak_(this->p_, 60, 246, 120, 44, 22, 0xFF9F0A), this->m_.vet, "Start", 0, 0x000000));
  }
  void timer_klaar_() {
    verloop_(this->p_, 0xFFB020, 0xF07F00);
    lv_obj_align(this->icoon_(this->p_, this->m_.klok_icoon, 0x111111), LV_ALIGN_TOP_MID, 0, 70);
    this->tekst_(this->p_, this->m_.titel, "De tijd is om", 130, 0x111111);
    this->tekst_(this->p_, this->m_.gewoon, "Tik om te sluiten", 176, 0x111111);
  }

  void update_() {
    const Bediening &b = bediening;
    if (b.voortgang >= 0) {
      this->tekst_(this->p_, this->m_.vet, "Bijwerken", 84);
      this->voortgang_ = this->tekst_(this->p_, this->m_.klok, "0%", 122);
      this->tekst_(this->p_, this->m_.gewoon, "Laat de stekker erin.\nHet paneel start daarna\nvanzelf opnieuw.", 196, 0x999AA3);
      return;
    }
    this->tekst_(this->p_, this->m_.vet, "Nieuwe versie", 62);
    this->tekst_(this->p_, this->m_.gewoon, b.update_versie.empty() ? "Je hebt de nieuwste." : ("Versie " + b.update_versie + " staat klaar.").c_str(), 96);
    this->tekst_(this->p_, this->m_.gewoon, "Je instellingen blijven staan.", 122, 0x999AA3);
    if (!b.update_versie.empty()) {
      lv_obj_t *ja = this->vlak_(this->p_, 36, 191, 168, 50, 25, 0xE6009C);
      verloop_(ja, 0xFF0046, 0xB801D4);
      lv_obj_set_style_bg_grad_dir(ja, LV_GRAD_DIR_HOR, 0);
      lv_obj_set_style_bg_color(ja, lv_color_hex(0xB801D4), 0);
      lv_obj_set_style_bg_grad_color(ja, lv_color_hex(0xFF0046), 0);
      lv_obj_center(this->tekst_(ja, this->m_.vet, "Bijwerken", 0));
    }
    lv_obj_center(this->tekst_(this->vlak_(this->p_, 60, 252, 120, 44, 22, 0x1F2029), this->m_.gewoon, "Later", 0));
  }

  void zet_rand_() {
    const Bediening &b = bediening;
    Rand r;
    if (b.rook()) r = {Rand::RING, 0, 1, 0xFFFFFF};
    else if (b.timer_klaar()) r = {Rand::RING, 0, 1, 0xFFFFFF};
    else if (b.scherm() == Scherm::MUZIEK && b.speaker()) r = {Rand::RING, 0, b.volume_nu() / 100.0f, 0xFFFFFF};
    else if (b.scherm() == Scherm::TIMER) r = {Rand::STREEPJES, 0, b.timer_rest() / 3600.0f, 0xFF9F0A, true};
    else if (b.scherm() == Scherm::UPDATE) {
      if (b.voortgang >= 0) r = {Rand::RING, 0, b.voortgang / 100.0f, 0xFF0046};
      else r.soort = Rand::VERLOOP;
    }
    else if (b.scherm() == Scherm::LAMPEN && b.blad() == Blad::KNOP) r = {Rand::RING, 0, b.groep_dim() / 100.0f, 0xFFFFFF};
    else if (b.scherm() == Scherm::ZONWERING && b.pagina() == 0 && b.zon_stand()) r = {Rand::RING, 0, *b.zon_stand() / 100.0f, 0xFFFFFF};
    else if (b.scherm() == Scherm::KLIMAAT) {
      r = {Rand::STREEPJES, 0, 0, 0xFFFFFF};
      if (b.instelbaar() && b.binnen) {
        const float a = b.bereik().deel(*b.doel_nu()), c = b.bereik().deel(*b.binnen);
        r.van = std::min(a, c);
        r.tot = std::max(a, c);
      }
    }
    zet_rand(this->rand_, r);
  }

  lv_obj_t *p_ = nullptr, *rand_ = nullptr, *cijfer_ = nullptr, *bij_ = nullptr, *tijd_ = nullptr, *voortgang_ = nullptr,
           *voorbij_ = nullptr, *lengte_ = nullptr;
  inline static std::shared_ptr<esphome::homey::Hoes> hoes_;
  std::array<lv_obj_t *, dev::N_LAMPEN> bollen_{};
  int getal_y_ = 0;
  Middelen m_{};
  bool verbonden_ = true;
  std::string vorig_;
};

inline Schermen schermen;

}  // namespace paneel
