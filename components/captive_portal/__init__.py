"""Eigen instelpagina op het bord: wifi en Homey.

Heeft bewust dezelfde naam als het portaal van ESPHome. De wifi-component start en stopt dat portaal
samen met het eigen wifinetwerk van het bord, en zo doet hij dat ook met deze versie. Het origineel
kent geen Homey-velden en laadt een upload voor nieuwe firmware zonder wachtwoord; deze versie niet.
"""
import gzip
from pathlib import Path

import esphome.codegen as cg
from esphome.components import network, web_server_base, web_server_idf, wifi
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_RAW_DATA_ID
from esphome.core import EsphomeError, HexInt, coroutine_with_priority
from esphome.coroutine import CoroPriority

AUTO_LOAD = ["web_server_base", "socket"]
DEPENDENCIES = ["wifi", "time"]
DOMAIN = "captive_portal"

captive_portal_ns = cg.esphome_ns.namespace("captive_portal")
CaptivePortal = captive_portal_ns.class_("CaptivePortal", cg.Component)


def _alleen_http(config):
    web_server_idf.require_plain_http(DOMAIN)
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CaptivePortal),
            cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(web_server_base.WebServerBase),
            cv.GenerateID(CONF_RAW_DATA_ID): cv.declare_id(cg.uint8),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.only_on_esp32,
    _alleen_http,
    network.require_ipv4(DOMAIN),
)


# Onder dit nummer bewaart ESPHome de wifi; wifi_opnieuw() in captive_portal.cpp gebruikt het.
WIFI_NUMMER = "88491487UL"


def FINAL_VALIDATE_SCHEMA(config):
    web_server_base.consume_captive_dns_sockets(config, DOMAIN)


@coroutine_with_priority(CoroPriority.CAPTIVE_PORTAL)
async def to_code(config):
    if WIFI_NUMMER not in (Path(wifi.__file__).parent / "wifi_component.cpp").read_text():
        raise EsphomeError("ESPHome bewaart wifi anders dan voorheen: pas wifi_opnieuw() aan")
    pagina = gzip.compress((Path(__file__).parent / "pagina.html").read_bytes(), mtime=0)
    data = cg.progmem_array(config[CONF_RAW_DATA_ID], [HexInt(b) for b in pagina])
    basis = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    var = cg.new_Pvariable(config[CONF_ID], basis, data, len(pagina))
    await cg.register_component(var, config)
    cg.add_define("USE_CAPTIVE_PORTAL")
    wifi.request_wifi_scan_results_lock()
