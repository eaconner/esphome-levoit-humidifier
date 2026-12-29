import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import (
    CONF_ID,
    ICON_WATER_PERCENT,
    ICON_EYE,
)

from .. import levoit_ns, CONF_LEVOIT_ID, Levoit

DEPENDENCIES = ["levoit"]
CODEOWNERS = ["@eaconner"]

CONF_WATER_TANK_INSTALLED = "water_tank_installed"
CONF_WATER_LEVEL = "water_level"

LevoitBinarySensor = levoit_ns.class_("LevoitBinarySensor", cg.Component, binary_sensor.BinarySensor)
LevoitBinarySensorPurpose = levoit_ns.enum("LevoitBinarySensorPurpose")

CONFIG_SCHEMA = (
    cv.Schema({
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_WATER_TANK_INSTALLED): binary_sensor.binary_sensor_schema(LevoitBinarySensor, icon=ICON_EYE),
        cv.Optional(CONF_WATER_LEVEL): binary_sensor.binary_sensor_schema(LevoitBinarySensor, icon=ICON_WATER_PERCENT),
    })
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if config_water_tank_installed := config.get(CONF_WATER_TANK_INSTALLED):
        var = await binary_sensor.new_binary_sensor(config_water_tank_installed, parent, LevoitBinarySensorPurpose.WATER_TANK_INSTALLED)
        await cg.register_component(var, config_water_tank_installed)

    if config_water_level := config.get(CONF_WATER_LEVEL):
        var = await binary_sensor.new_binary_sensor(config_water_level, parent, LevoitBinarySensorPurpose.WATER_LEVEL)
        await cg.register_component(var, config_water_level)