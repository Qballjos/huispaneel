"""Verbinding met Homey via het eigen netwerk.

Adres en sleutel komen van de instelpagina op het bord (captive_portal). Hier staan alleen de namen
van apparaten, moods en flows; het paneel zoekt de bijbehorende ID's zelf op bij Homey.
"""
from esphome import automation
import esphome.codegen as cg
from esphome.components import captive_portal, esp32
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["wifi", "captive_portal"]

homey_ns = cg.esphome_ns.namespace("homey")
Homey = homey_ns.class_("Homey", cg.Component)
Dev = homey_ns.enum("Dev", is_class=True)

DEVS = [
    "hanglamp", "midden", "links", "tvlamp", "tvstrip", "schilderij", "thermostaat",
    "rook", "voordeur", "keukendeur", "zolderdeur", "muziek",
]

CONF_PORTAAL = "portaal_id"
CONF_APPARATEN = "apparaten"
CONF_MOODS = "moods"
CONF_FLOWS = "flows"
CONF_ON_WAARDE = "on_waarde"

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(Homey),
            cv.GenerateID(CONF_PORTAAL): cv.use_id(captive_portal.CaptivePortal),
            cv.Required(CONF_APPARATEN): cv.Schema({cv.Required(d): cv.string_strict for d in DEVS}),
            cv.Optional(CONF_MOODS, default=[]): cv.ensure_list(cv.string_strict),
            cv.Optional(CONF_FLOWS, default=[]): cv.ensure_list(cv.string_strict),
            # dev, cap en waarde; zie Melding in motor.h
            cv.Optional(CONF_ON_WAARDE): automation.validate_automation(single=True),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.only_on_esp32,
)


async def to_code(config):
    esp32.include_builtin_idf_component("esp_http_client")
    var = cg.new_Pvariable(config[CONF_ID], await cg.get_variable(config[CONF_PORTAAL]))
    await cg.register_component(var, config)
    for d in DEVS:
        cg.add(var.apparaat(getattr(Dev, d.upper()), config[CONF_APPARATEN][d]))
    for m in config[CONF_MOODS]:
        cg.add(var.voeg_mood_toe(m))
    for f in config[CONF_FLOWS]:
        cg.add(var.voeg_flow_toe(f))
    if CONF_ON_WAARDE in config:
        await automation.build_automation(
            var.bij_waarde(),
            [(Dev, "dev"), (cg.std_string, "cap"), (cg.std_string, "waarde")],
            config[CONF_ON_WAARDE],
        )
