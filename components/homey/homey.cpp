#include "homey.h"
#ifdef USE_ESP32
#include <esp_heap_caps.h>
#include <esp32/rom/tjpgd.h>  // JPEG uitpakken zit al in de chip
#include "esphome/components/network/util.h"
#include "esphome/core/log.h"

namespace esphome::homey {

ESPHOME_LOG_TAG(TAG, "homey");

void Homey::setup() {
  this->pref_ = global_preferences->make_preference<Keuze>(fnv1_hash("huispaneel_keuze_1"), true);
  if (!this->pref_.load(&this->keuze_) || this->keuze_.aantal > std::size(this->keuze_.vinkjes)) this->keuze_ = {};
  this->keuze_.ruimte[sizeof(this->keuze_.ruimte) - 1] = '\0';
}

void Homey::ruimte(const std::string &id) {
  if (id.size() >= sizeof(this->keuze_.ruimte)) return;
  memset(this->keuze_.ruimte, 0, sizeof(this->keuze_.ruimte));
  memcpy(this->keuze_.ruimte, id.data(), id.size());
  this->pref_.save(&this->keuze_);
  global_preferences->sync();  // meteen: ook als iemand direct daarna de stekker eruit trekt
  if (this->motor_) this->motor_->ruimte(id);
}

void Homey::vink(const std::string &id) {
  auto &k = this->keuze_;
  const uint32_t h = kenmerk(id);
  auto *eind = k.vinkjes + k.aantal, *er = std::find(k.vinkjes, eind, h);
  if (er != eind) {
    std::copy(er + 1, eind, er);
    k.vinkjes[--k.aantal] = 0;
  } else {
    if (k.aantal == std::size(k.vinkjes)) std::copy(k.vinkjes + 1, eind, k.vinkjes), k.aantal--;  // vol: het oudste vervalt
    k.vinkjes[k.aantal++] = h;
  }
  this->pref_.save(&k);
}

void Homey::dump_config() {
  // Bewust geen adres of sleutel in het logboek.
  ESP_LOGCONFIG(TAG, "Homey: %s", this->portaal_->homey_ingesteld() ? "ingesteld" : "nog niet ingesteld");
}

void Homey::loop() {
  const uint32_t nu = millis();
  if ((!this->motor_ || nu - this->gekeken_ >= 1000) && this->portaal_->homey_ingesteld()) {
    this->gekeken_ = nu;
    // Ook na opnieuw invullen op de instelpagina gelden meteen de nieuwe gegevens.
    if (this->adres_ != this->portaal_->homey_adres() || this->sleutel_ != this->portaal_->homey_sleutel()) {
      std::lock_guard<std::mutex> slot(this->slot_);
      this->adres_ = this->portaal_->homey_adres();
      this->sleutel_ = this->portaal_->homey_sleutel();
      this->nieuw_ = true;
      if (this->motor_) this->motor_->nieuwe_sleutel();
    }
    if (!this->motor_) {
      this->motor_ = std::make_unique<Motor>(
          [this](const Verzoek &v, const Ontvanger &uit) { return this->vraag_(v, uit); },
          [this](const std::string &pad, const std::function<bool()> &stop) { return this->laad_hoes_(pad, stop); });
      this->motor_->actief(this->wakker_);
      this->motor_->ruimte(this->keuze_.ruimte);
      // Eigen taak: een antwoord kan honderden milliseconden duren en het scherm mag niet haperen.
      if (xTaskCreatePinnedToCore(taak, "homey", 8192, this, 1, nullptr, 0) != pdPASS) {
        ESP_LOGE(TAG, "Geen geheugen voor de verbinding met Homey");
        this->mark_failed();
        return;
      }
    }
  }
  if (!this->motor_) return;
  if (!this->ooit_ && this->status() == Status::OK) this->ooit_ = true;
  for (auto &m : this->motor_->ophalen()) this->bij_waarde_.trigger(m.dev, m.cap, m.waarde);
}

Status Homey::status() const {
  if (!this->motor_ || !network::is_connected()) return Status::GEEN_VERBINDING;
  return this->motor_->status();
}

void Homey::taak(void *zelf) {
  auto *h = static_cast<Homey *>(zelf);
  while (true) {
    const bool bezig = network::is_connected() && h->motor_->stap(millis());
    vTaskDelay(pdMS_TO_TICKS(bezig ? 10 : 50));
  }
}

esp_err_t Homey::ontvang(esp_http_client_event_t *e) {
  if (e->event_id == HTTP_EVENT_ON_DATA && e->user_data != nullptr)
    (*static_cast<const Ontvanger *>(e->user_data))(static_cast<const char *>(e->data), e->data_len);
  return ESP_OK;
}

int Homey::vraag_(const Verzoek &v, const Ontvanger &uit) {
  {
    std::lock_guard<std::mutex> slot(this->slot_);
    if (this->nieuw_ || this->client_ == nullptr) {
      if (this->client_ != nullptr) esp_http_client_cleanup(this->client_);
      this->basis_ = "http://" + this->adres_;
      esp_http_client_config_t c{};
      c.url = this->basis_.c_str();
      c.timeout_ms = 5000;
      c.buffer_size = 1024;
      c.buffer_size_tx = 1024;
      c.keep_alive_enable = true;
      c.disable_auto_redirect = true;  // de sleutel gaat alleen naar het ingevulde adres
      c.max_authorization_retries = -1;
      c.event_handler = ontvang;
      this->client_ = esp_http_client_init(&c);
      if (this->client_ == nullptr) return 0;
      esp_http_client_set_header(this->client_, "Authorization", ("Bearer " + this->sleutel_).c_str());
      this->nieuw_ = false;
    }
  }
  auto *c = this->client_;
  // Homey sluit een stille verbinding na enkele seconden. Zonder dit zou je eerste tik daarop stranden.
  if (millis() - this->laatst_ > 2000) esp_http_client_close(c);
  const bool lezen = v.methode[0] == 'G', starten = v.methode[1] == 'O';  // GET, PUT of POST
  esp_http_client_set_url(c, (this->basis_ + v.pad).c_str());
  esp_http_client_set_method(c, lezen ? HTTP_METHOD_GET : starten ? HTTP_METHOD_POST : HTTP_METHOD_PUT);
  esp_http_client_set_post_field(c, lezen ? nullptr : v.body.c_str(), lezen ? 0 : v.body.size());
  if (!lezen) esp_http_client_set_header(c, "Content-Type", "application/json");
  esp_http_client_set_user_data(c, const_cast<Ontvanger *>(&uit));
  const esp_err_t fout = esp_http_client_perform(c);
  this->laatst_ = millis();
  const int code = fout == ESP_OK ? esp_http_client_get_status_code(c) : 0;
  esp_http_client_set_user_data(c, nullptr);
  esp_http_client_set_post_field(c, nullptr, 0);
  if (code < 200 || code >= 300) {
    ESP_LOGW(TAG, "%s mislukt: %s, status %d", v.methode, esp_err_to_name(fout), code);
    esp_http_client_close(c);  // de volgende keer met een verse verbinding
  }
  return code;
}

bool Homey::laad_hoes_(const std::string &pad, const std::function<bool()> &stop) {
  // Groot als er ruim geheugen is, anders klein, anders niet. De rest blijft vrij voor wifi en de updatecontrole.
  constexpr size_t RESERVE = 50000, WERK = 4000;
  const size_t vrij = heap_caps_get_free_size(MALLOC_CAP_8BIT), blok = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  int n = 0;
  for (int k : {100, 200})
    if (blok > Hoes::bytes(k) + 64 && vrij > Hoes::bytes(k) + WERK + RESERVE) n = k;
  auto hoes = n ? Hoes::maak(n) : nullptr;
  std::unique_ptr<uint8_t[]> werk(new (std::nothrow) uint8_t[WERK]);
  if (!hoes || !werk) {
    ESP_LOGW(TAG, "Geen geheugen voor de albumhoes, %u vrij", (unsigned) vrij);
    return false;
  }
  struct Bron {
    esp_http_client_handle_t client;
    const std::function<bool()> &stop;
    Hoes &hoes;
    int b, h;
  } bron{this->client_, stop, *hoes, 0, 0};
  auto *c = this->client_;
  esp_http_client_close(c);
  esp_http_client_set_url(c, (this->basis_ + pad).c_str());
  esp_http_client_set_method(c, HTTP_METHOD_GET);
  esp_http_client_set_post_field(c, nullptr, 0);
  JDEC jd;
  int fout = -1;
  if (esp_http_client_open(c, 0) == ESP_OK && esp_http_client_fetch_headers(c) >= 0 && esp_http_client_get_status_code(c) == 200) {
    fout = jd_prepare(&jd, [](JDEC *j, BYTE *naar, UINT aantal) -> UINT {
      auto *x = static_cast<Bron *>(j->device);
      char weg[64];  // zonder bestemming: overslaan
      UINT k = 0;
      while (k < aantal && !x->stop()) {
        const int r = esp_http_client_read(x->client, naar ? (char *) naar + k : weg, naar ? aantal - k : std::min<UINT>(aantal - k, sizeof(weg)));
        if (r <= 0) break;
        k += r;
      }
      return k;
    }, werk.get(), WERK, &bron);
    if (fout == JDR_OK) {
      BYTE s = 0;
      while (s < 3 && (int) (std::min(jd.width, jd.height) >> (s + 1)) >= n) s++;
      bron.b = jd.width >> s;
      bron.h = jd.height >> s;
      fout = jd_decomp(&jd, [](JDEC *j, void *rgb, JRECT *r) -> UINT {
        auto *x = static_cast<Bron *>(j->device);
        x->hoes.blok(r->left, r->top, r->right, r->bottom, static_cast<const uint8_t *>(rgb), x->b, x->h);
        return 1;
      }, s);
    }
  }
  esp_http_client_close(c);  // ook als er nog een stuk van het plaatje onderweg is
  if (fout != JDR_OK) {
    if (!stop()) ESP_LOGW(TAG, "Albumhoes mislukt: status %d, fout %d", esp_http_client_get_status_code(c), fout);
    return false;
  }
  ESP_LOGD(TAG, "Albumhoes van %d punten, daarvoor %u vrij", n, (unsigned) vrij);
  std::lock_guard<std::mutex> slot(this->slot_);
  this->hoes_ = std::move(hoes);
  return true;
}

}  // namespace esphome::homey
#endif
