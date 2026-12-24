"""Verbinding met Homey via het eigen netwerk.

Adres en sleutel komen van de instelpagina op het bord (captive_portal), de ruimte kies je op het scherm.
Wat er in die ruimte te bedienen valt zoekt het paneel zelf op in Homey; hier staan dus geen namen.
"""
from esphome import automation
import esphome.codegen as cg
from esphome.components import captive_portal, esp32
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["wifi", "captive_portal"]

homey_ns = cg.esphome_ns.namespace("homey")
Homey = homey_ns.class_("Homey", cg.Component)

CONF_PORTAAL = "portaal_id"
CONF_ON_WAARDE = "on_waarde"

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(Homey),
            cv.GenerateID(CONF_PORTAAL): cv.use_id(captive_portal.CaptivePortal),
            # dev, cap en waarde; zie Melding in motor.h
            cv.Optional(CONF_ON_WAARDE): automation.validate_automation(single=True),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.only_on_esp32,
)


async def to_code(config):
    esp32.include_builtin_idf_component("esp_http_client")
    esp32.include_builtin_idf_component("tcp_transport")  # websocket, om live mee te luisteren
    var = cg.new_Pvariable(config[CONF_ID], await cg.get_variable(config[CONF_PORTAAL]))
    await cg.register_component(var, config)
    if CONF_ON_WAARDE in config:
        await automation.build_automation(
            var.bij_waarde(),
            [(cg.int_, "dev"), (cg.std_string, "cap"), (cg.std_string, "waarde")],
            config[CONF_ON_WAARDE],
        )
