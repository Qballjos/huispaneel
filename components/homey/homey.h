#pragma once
#include "esphome/core/defines.h"
#ifdef USE_ESP32
#include <memory>
#include <string>
#include <esp_http_client.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/components/captive_portal/captive_portal.h"
#include "hoes.h"
#include "motor.h"

namespace esphome::homey {

class Homey final : public Component {
 public:
  explicit Homey(captive_portal::CaptivePortal *portaal) : portaal_(portaal) {}
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

  // Bij het opstarten, uit de configuratie
  void apparaat(Dev d, const std::string &naam) { this->namen_.apparaat[(size_t) d] = naam; }
  void voeg_mood_toe(const std::string &naam) { this->namen_.moods.push_back(naam); }
  void voeg_flow_toe(const std::string &naam) { this->namen_.flows.push_back(naam); }

  // Voor het scherm, alleen vanuit de hoofdlus. Zolang Homey niet is ingesteld gebeurt er niets.
  void zet(Dev d, const char *cap, const std::string &json) { if (this->motor_) this->motor_->zet(d, cap, json, millis()); }
  void mood(uint8_t i) { if (this->motor_) this->motor_->mood(i, millis()); }
  void flow(uint8_t i) { if (this->motor_) this->motor_->flow(i, millis()); }
  void actief(bool wakker) { this->wakker_ = wakker; if (this->motor_) this->motor_->actief(wakker); }
  void muziek_open(bool open) { if (this->motor_) this->motor_->muziek_open(open); }
  /// De albumhoes, een keer op te halen na het bericht "hoes" = "nieuw".
  std::shared_ptr<Hoes> hoes() {
    std::lock_guard<std::mutex> slot(this->slot_);
    return std::move(this->hoes_);
  }
  Status status() const;
  /// Of er sinds het opstarten al eens antwoord van Homey was.
  bool ooit() const { return this->ooit_; }
  Trigger<Dev, std::string, std::string> *bij_waarde() { return &this->bij_waarde_; }

 protected:
  static void taak(void *zelf);
  static esp_err_t ontvang(esp_http_client_event_t *e);
  int vraag_(const Verzoek &v, const Ontvanger &uit);
  bool laad_hoes_(const std::string &pad, const std::function<bool()> &stop);

  captive_portal::CaptivePortal *portaal_;
  Namen namen_;
  std::unique_ptr<Motor> motor_;  // bestaat zodra Homey is ingesteld
  Trigger<Dev, std::string, std::string> bij_waarde_;
  bool wakker_{true}, ooit_{false};
  uint32_t gekeken_{0};

  std::mutex slot_;  // adres en sleutel: geschreven in de hoofdlus, gelezen door de taak; de hoes andersom
  std::string adres_, sleutel_;
  std::shared_ptr<Hoes> hoes_;
  bool nieuw_{false};

  // Alleen van de taak
  esp_http_client_handle_t client_{nullptr};
  std::string basis_;
  uint32_t laatst_{0};
};

}  // namespace esphome::homey
#endif
