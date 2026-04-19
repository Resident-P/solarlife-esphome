import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import ble_client
from esphome.const import CONF_ID, CONF_UPDATE_INTERVAL

AUTO_LOAD = ["sensor"]
DEPENDENCIES = ["ble_client"]
CODEOWNERS = ["@Resident-P"]
MULTI_CONF = True

CONF_SOLARLIFE_ID = "solarlife_id"
CONF_UPDATE_INTERVAL = "update_interval"

solarlife_ns = cg.esphome_ns.namespace("solarlife")
SolarlifeComponent = solarlife_ns.class_(
    "SolarlifeComponent", ble_client.BLEClientNode, cg.PollingComponent
)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(SolarlifeComponent),
        cv.Optional(
            CONF_UPDATE_INTERVAL, default="10s"
        ): cv.positive_time_period_milliseconds,
    }
).extend(ble_client.BLE_CLIENT_SCHEMA).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await ble_client.register_ble_node(var, config)
    cg.add(var.set_update_interval(config[CONF_UPDATE_INTERVAL]))
