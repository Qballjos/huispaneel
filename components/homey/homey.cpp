#include "homey.h"
#ifdef USE_ESP32
#include "esphome/components/network/util.h"
#include "esphome/core/log.h"

namespace esphome::homey {

ESPHOME_LOG_TAG(TAG, "homey");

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
    }
    if (!this->motor_) {
      this->motor_ = std::make_unique<Motor>(
          [this](const Verzoek &v, const Ontvanger &uit) { return this->vraag_(v, uit); }, this->namen_);
      this->motor_->actief(this->wakker_);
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

}  // namespace esphome::homey
#endif
