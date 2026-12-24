#include "captive_portal.h"
#ifdef USE_CAPTIVE_PORTAL
#include <bootloader_random.h>
#include <esp_netif.h>
#include <esp_random.h>
#include <lwip/sockets.h>
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/components/wifi/scan_list.h"
#include "esphome/components/time/posix_tz.h"
#include "esphome/components/wifi/wifi_component.h"

namespace esphome::captive_portal {

ESPHOME_LOG_TAG(TAG, "instelpagina");

CaptivePortal *global_captive_portal = nullptr;  // NOLINT

struct WachtwoordOpslag {
  char tekst[11];
};

CaptivePortal::CaptivePortal(web_server_base::WebServerBase *base, const uint8_t *pagina, size_t lengte)
    : base_(base), pagina_(pagina), lengte_(lengte) {
  global_captive_portal = this;
}

void CaptivePortal::setup() {
  this->disable_loop();
  this->homey_pref_ = global_preferences->make_preference<HomeyOpslag>(fnv1_hash("huispaneel_homey_1"), true);
  if (!this->homey_pref_.load(&this->homey_))
    this->homey_ = {};
  this->homey_.adres[sizeof(this->homey_.adres) - 1] = '\0';
  this->homey_.sleutel[sizeof(this->homey_.sleutel) - 1] = '\0';

  // Zonder ingevulde tijdzone geldt die uit huispaneel.yaml.
  this->tijd_pref_ = global_preferences->make_preference<time::ParsedTimezone>(fnv1_hash("huispaneel_tijdzone_1"), true);
  time::ParsedTimezone zone{};
  if (this->tijd_pref_.load(&zone))
    time::set_global_tz(zone);

  auto pref = global_preferences->make_preference<WachtwoordOpslag>(fnv1_hash("huispaneel_ap_1"), true);
  WachtwoordOpslag w{};
  if (!pref.load(&w) || strnlen(w.tekst, sizeof(w.tekst)) != sizeof(w.tekst) - 1) {
    bootloader_random_enable();  // zonder wifi is esp_random() anders voorspelbaar
    const auto nieuw = instellingen::maak_wachtwoord([] { return esp_random(); });
    bootloader_random_disable();
    memcpy(w.tekst, nieuw.c_str(), sizeof(w.tekst));
    pref.save(&w);
    global_preferences->sync();
  }
  this->wachtwoord_ = w.tekst;

  uint8_t mac[6];
  get_mac_address_raw(mac);
  char naam[24];
  snprintf(naam, sizeof(naam), "Huispaneel-%02X%02X", mac[4], mac[5]);
  this->netwerk_ = naam;

  auto ap = wifi::global_wifi_component->get_ap();
  ap.set_ssid(this->netwerk_);
  ap.set_password(this->wachtwoord_);
  wifi::global_wifi_component->set_ap(ap);
}

void CaptivePortal::start() {
  if (this->active_)
    return;
  this->base_->init();
  if (!this->initialized_)
    this->base_->add_handler(this);  // weigert ook verzoeken vanaf andere websites
  this->initialized_ = true;
  this->dns_.start(wifi::global_wifi_component->wifi_soft_ap_ip());
  this->active_ = true;
  this->enable_loop();
  ESP_LOGI(TAG, "Instelpagina open");
}

void CaptivePortal::end() {
  if (!this->active_)
    return;
  this->active_ = false;
  this->disable_loop();
  this->base_->deinit();
  this->dns_.stop();
  ESP_LOGI(TAG, "Instelpagina dicht");
}

void CaptivePortal::wifi_opnieuw() {
  // ESPHome kan opgeslagen wifi niet wissen. Een waarde van een andere lengte onder hetzelfde nummer telt als leeg.
  // __init__.py controleert bij het bouwen of dit nummer nog klopt.
  uint8_t leeg = 0;
  auto pref = global_preferences->make_preference<uint8_t>(88491487UL, true);
  pref.save(&leeg);
  global_preferences->sync();
  App.safe_reboot();
}

void CaptivePortal::alles_wissen() {
  global_preferences->reset();
  App.safe_reboot();
}

/// Kwam het verzoek binnen via het eigen netwerk van het bord, en niet via de wifi in huis?
static bool via_eigen_netwerk(httpd_req_t *req) {
  sockaddr_storage a{};
  socklen_t n = sizeof(a);
  if (getsockname(httpd_req_to_sockfd(req), reinterpret_cast<sockaddr *>(&a), &n) != 0)
    return false;
  uint32_t ip = 0;
  if (a.ss_family == AF_INET) {
    ip = reinterpret_cast<sockaddr_in *>(&a)->sin_addr.s_addr;
#if LWIP_IPV6
  } else if (a.ss_family == AF_INET6) {
    const auto &a6 = reinterpret_cast<sockaddr_in6 *>(&a)->sin6_addr;
    if (!IN6_IS_ADDR_V4MAPPED(&a6))
      return false;
    memcpy(&ip, reinterpret_cast<const uint8_t *>(&a6) + 12, 4);
#endif
  }
  esp_netif_ip_info_t info{};
  auto *netif = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  return netif != nullptr && esp_netif_get_ip_info(netif, &info) == ESP_OK && ip != 0 && ip == info.ip.addr;
}

bool CaptivePortal::canHandle(AsyncWebServerRequest *request) const {
  return this->active_ && (request->method() == HTTP_GET || request->method() == HTTP_POST);
}

void CaptivePortal::handleRequest(AsyncWebServerRequest *request) {
  if (!via_eigen_netwerk(*request)) {
    request->send(403);
    return;
  }
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  const StringRef url = request->url_to(buf);
  if (request->method() == HTTP_POST) {
    if (url == "/opslaan") {
      this->bewaar_(request);
    } else {
      request->send(404);
    }
    return;
  }
  if (url == "/status.json") {
    this->stuur_status_(request);
    return;
  }
  // Elk ander adres krijgt de pagina: zo opent een telefoon haar vanzelf.
  auto *antwoord = request->beginResponse(200, "text/html; charset=utf-8", this->pagina_, this->lengte_);
  antwoord->addHeader("Content-Encoding", "gzip");
  antwoord->addHeader("Cache-Control", "no-store");
  request->send(antwoord);
}

/// Netwerken in de buurt en het Homey-adres. De sleutel en wachtwoorden gaan nooit terug naar de pagina.
void CaptivePortal::stuur_status_(AsyncWebServerRequest *request) {
  auto *uit = request->beginResponseStream("application/json");
  uit->addHeader("Cache-Control", "no-store");
  {
    LockGuard slot(this->slot_);
    uit->printf(R"({"adres":"%s","sleutel":%s,"netwerken":[)", this->homey_.adres,
                this->homey_ingesteld() ? "true" : "false");
  }
  {
    wifi::ScanResultsLock lock(wifi::global_wifi_component);
    const auto &lijst = wifi::global_wifi_component->get_scan_result();
    char ssid[32 * JSON_ESCAPE_MAX_EXPANSION + 1];
    bool eerste = true, beveiligd = false;
    for (const auto &net : lijst) {
      if (!wifi::should_show_scan_entry(lijst, net, beveiligd))
        continue;
      json_escape_into_buffer(ssid, net.get_ssid());
      uit->printf(R"(%s"%s")", eerste ? "" : ",", ssid);
      eerste = false;
    }
  }
  uit->print("]}");
  request->send(uit);
}

void CaptivePortal::bewaar_(AsyncWebServerRequest *request) {
  instellingen::Invoer in{request->arg("ssid"), request->arg("wachtwoord"), request->arg("adres"),
                          request->arg("sleutel")};
  const char *fout;
  {
    LockGuard slot(this->slot_);
    fout = instellingen::fout(in, this->homey_ingesteld(), this->homey_.adres);
  }
  if (fout != nullptr) {
    request->send(422, "text/plain; charset=utf-8", fout);
    return;
  }
  const auto zone = instellingen::tijdzone(request->arg("tijdzone"));
  request->send(200, "text/plain; charset=utf-8", "Opgeslagen");
  // Opslaan en verbinden horen in de hoofdlus, en pas nadat het antwoord onderweg is.
  this->set_timeout("opslaan", 500, [this, in, zone]() {
    if (zone) {
      auto regel = [](const instellingen::Klokwissel &k) {
        return time::DSTRule{k.seconde, 0, k.maand ? time::DSTRuleType::MONTH_WEEK_DAY : time::DSTRuleType::NONE, (uint8_t) k.maand,
                             (uint8_t) k.week, (uint8_t) k.dag};
      };
      time::ParsedTimezone z{zone->winter, zone->zomer, regel(zone->begin), regel(zone->eind)};
      time::set_global_tz(z);
      this->tijd_pref_.save(&z);
    }
    if (!in.sleutel.empty()) {
      LockGuard slot(this->slot_);
      this->homey_ = {};
      strncpy(this->homey_.adres, in.adres.c_str(), sizeof(this->homey_.adres) - 1);
      strncpy(this->homey_.sleutel, in.sleutel.c_str(), sizeof(this->homey_.sleutel) - 1);
      this->homey_pref_.save(&this->homey_);
    }
    wifi::global_wifi_component->save_wifi_sta(in.ssid, in.wachtwoord);
    ESP_LOGI(TAG, "Instellingen opgeslagen, wifi wordt geprobeerd");
  });
}

}  // namespace esphome::captive_portal
#endif
