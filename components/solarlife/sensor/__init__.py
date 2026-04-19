import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import (
    CONF_ID,
    DEVICE_CLASS_VOLTAGE,
    DEVICE_CLASS_CURRENT,
    DEVICE_CLASS_POWER,
    DEVICE_CLASS_BATTERY,
    DEVICE_CLASS_TEMPERATURE,
    DEVICE_CLASS_ENERGY,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_VOLT,
    UNIT_AMPERE,
    UNIT_WATT,
    UNIT_PERCENT,
    UNIT_CELSIUS,
    UNIT_KILOWATT_HOURS,
)

from .. import SolarlifeComponent, solarlife_ns, CONF_SOLARLIFE_ID

DEPENDENCIES = ["solarlife"]

SolarlifeSensor = solarlife_ns.class_(
    "SolarlifeSensor", sensor.Sensor, cg.Component
)

# ... остальные константы и SENSOR_TYPES без изменений ...

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_SOLARLIFE_ID): cv.use_id(SolarlifeComponent),
    }
).extend({cv.Optional(type): schema for type, schema in SENSOR_TYPES.items()})

async def to_code(config):
    parent = await cg.get_variable(config[CONF_SOLARLIFE_ID])
    for type, schema in SENSOR_TYPES.items():
        if type in config:
            sens = cg.new_Pvariable(config[type][CONF_ID], SolarlifeSensor)
            await sensor.register_sensor(sens, config[type])
            cg.add(sens.set_parent(parent))
            cg.add(sens.set_type(type))
