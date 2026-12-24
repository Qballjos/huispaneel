#pragma once
#include "esphome/core/defines.h"
#ifdef USE_CAPTIVE_PORTAL
#include <string>
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include "esphome/core/preferences.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/components/web_server_base/captive_dns.h"
#include "instellingen.h"

namespace esphome::captive_portal {

struct HomeyOpslag {
  char adres[16];
  char sleutel[201];
};

class CaptivePortal final : public AsyncWebHandler, public Component {
 public:
  CaptivePortal(web_server_base::WebServerBase *base, const uint8_t *pagina, size_t lengte);
  void setup() override;
  void loop() override { this->dns_.loop(); }
  // Voor de lichtsensor en wifi: het toevalsgetal voor het wachtwoord gebruikt hun hardware.
  float get_setup_priority() const override { return setup_priority::BUS; }

  // Deze drie roept de wifi-component van ESPHome aan.
  void start();
  void end();
  bool is_active() const { return this->active_; }

  // Voor het scherm en de koppeling met Homey. Alleen vanuit de hoofdlus gebruiken.
  const std::string &netwerk() const { return this->netwerk_; }
  const std::string &wachtwoord() const { return this->wachtwoord_; }
  std::string qr() const { return instellingen::wifi_qr(this->netwerk_, this->wachtwoord_); }
  bool homey_ingesteld() const { return this->homey_.sleutel[0] != '\0'; }
  const char *homey_adres() const { return this->homey_.adres; }
  const char *homey_sleutel() const { return this->homey_.sleutel; }
  /// Vergeet alleen de wifi en start opnieuw op: dan gaat de instelpagina meteen open. De rest blijft staan.
  void wifi_opnieuw();
  /// Wist wifi, Homey, ruimte, ijking en het eigen wachtwoord en start opnieuw op.
  void alles_wissen();

  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;

 protected:
  void stuur_status_(AsyncWebServerRequest *request);
  void bewaar_(AsyncWebServerRequest *request);

  web_server_base::WebServerBase *base_;
  const uint8_t *pagina_;
  size_t lengte_;
  web_server_base::CaptiveDNS dns_;
  ESPPreferenceObject homey_pref_, tijd_pref_;
  HomeyOpslag homey_{};
  Mutex slot_;  // homey_ wordt in de hoofdlus geschreven en door de webserver gelezen
  std::string netwerk_, wachtwoord_;
  bool initialized_{false};
  bool active_{false};
};

extern CaptivePortal *global_captive_portal;  // NOLINT

}  // namespace esphome::captive_portal
#endif
