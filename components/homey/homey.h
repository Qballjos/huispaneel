#pragma once
#include "esphome/core/defines.h"
#ifdef USE_ESP32
#include <memory>
#include <string>
#include <esp_http_client.h>
#include <esp_transport.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/preferences.h"
#include "esphome/components/captive_portal/captive_portal.h"
#include "hoes.h"
#include "live.h"
#include "motor.h"

namespace esphome::homey {

class Homey final : public Component {
 public:
  explicit Homey(captive_portal::CaptivePortal *portaal) : portaal_(portaal) {}
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

  void setup() override;

  // Voor het scherm, alleen vanuit de hoofdlus. Zolang Homey niet is ingesteld gebeurt er niets.
  void zet(int d, const char *cap, const std::string &json) { if (this->motor_) this->motor_->zet(d, cap, json, millis()); }
  void mood(int i) { if (this->motor_) this->motor_->mood(i, millis()); }
  void flow(int i) { if (this->motor_) this->motor_->flow(i, millis()); }
  void actief(bool wakker) { this->wakker_ = wakker; if (this->motor_) this->motor_->actief(wakker); }
  void muziek_open(bool open) { if (this->motor_) this->motor_->muziek_open(open); }
  /// De albumhoes, een keer op te halen na het bericht "hoes" = "nieuw".
  std::shared_ptr<Hoes> hoes() {
    std::lock_guard<std::mutex> slot(this->slot_);
    return std::move(this->hoes_);
  }
  /// In welke ruimte het paneel staat. Blijft bewaard, net als de vinkjes.
  void ruimte(const std::string &id);
  void vink(const std::string &id);
  void zoek() { if (this->motor_) this->motor_->zoek(); }
  std::shared_ptr<const Inhoud> inhoud() { return this->motor_ ? this->motor_->inhoud() : nullptr; }
  std::vector<uint32_t> vinkjes() const { return {this->keuze_.vinkjes, this->keuze_.vinkjes + this->keuze_.aantal}; }
  Status status() const;
  /// Of er sinds het opstarten al eens antwoord van Homey was.
  bool ooit() const { return this->ooit_; }
  Trigger<int, std::string, std::string> *bij_waarde() { return &this->bij_waarde_; }

 protected:
  static void taak(void *zelf);
  static esp_err_t ontvang(esp_http_client_event_t *e);
  int vraag_(const Verzoek &v, const Ontvanger &uit);
  bool laad_hoes_(const std::string &pad, const std::function<bool()> &stop);
  void live_stap_();
  void live_open_(uint32_t nu);
  void live_dicht_();

  captive_portal::CaptivePortal *portaal_;
  struct Keuze {
    char ruimte[65];
    uint8_t aantal;
    uint32_t vinkjes[48];  // kenmerken van alles waarvan het vinkje is omgezet
  } keuze_{};
  ESPPreferenceObject pref_;
  std::unique_ptr<Motor> motor_;  // bestaat zodra Homey is ingesteld
  Trigger<int, std::string, std::string> bij_waarde_;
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
  std::unique_ptr<Live> live_;
  esp_transport_handle_t tcp_{nullptr}, ws_{nullptr};
  bool live_nieuw_{false};  // bewaakt door slot_: er is een ander adres of een andere sleutel
  bool ws_fout_{false};
  uint32_t live_lijst_{0}, live_wacht_{0}, live_op_{0};
  int live_pogingen_{0}, ws_gelezen_{0};
};

}  // namespace esphome::homey
#endif
