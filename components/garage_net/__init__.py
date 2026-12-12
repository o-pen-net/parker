"""Use ESPHome's captive DNS with the garage page and a POST-only Wi-Fi form."""

import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import web_server_base, wifi
from esphome.components.esphome.ota import ESPHomeOTAComponent
from esphome.const import (
    CONF_ENABLE_ON_BOOT, CONF_ID, CONF_LOG, CONF_NETWORKS, CONF_OTA,
    CONF_PASSWORD, CONF_SSID, CONF_WEB_SERVER, CONF_WIFI,
)
from esphome.core import CORE

DEPENDENCIES = ["wifi", "web_server", "ota"]
CONFLICTS_WITH = ["captive_portal"]

GarageNetwork = cg.esphome_ns.namespace("garage_net").class_("GarageNetwork", cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(GarageNetwork),
    cv.Required(CONF_OTA): cv.use_id(ESPHomeOTAComponent),
})


def final_validate(config):
    full = fv.full_config.get()
    if full[CONF_WIFI][CONF_ENABLE_ON_BOOT]:
        raise cv.Invalid("Set wifi.enable_on_boot to false so safe mode stays offline.")
    if full[CONF_WEB_SERVER][CONF_LOG]:
        raise cv.Invalid("Set web_server.log to false to keep the serial log off the network.")
    web_server_base.consume_captive_dns_sockets(config, "garage_net")


FINAL_VALIDATE_SCHEMA = final_validate


async def to_code(config):
    # Safe mode returns with Wi-Fi still disabled. It has no pads to unlock OTA.
    await cg.past_safe_mode()
    ota = await cg.get_variable(config[CONF_OTA])
    var = cg.new_Pvariable(config[CONF_ID], ota)
    await cg.register_component(var, config)
    # web_server.local would also replace the garage page with the stock UI.
    cg.add_define("USE_WEBSERVER_CAPTIVE")
    wifi.request_wifi_scan_results()
    wifi.request_wifi_scan_results_lock()
    networks = CORE.config[CONF_WIFI].get(CONF_NETWORKS, [])
    if len(networks) == 1:
        pair = (networks[0].get(CONF_SSID), networks[0].get(CONF_PASSWORD))
        if pair in (("your Wi-Fi name", "your Wi-Fi password"), ("your wifi name", "your wifi password")):
            cg.add_define("GARAGE_SETUP_PLACEHOLDER")
