import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import (
    CONF_ID,
    DEVICE_CLASS_HUMIDITY,
    DEVICE_CLASS_TEMPERATURE,
    STATE_CLASS_MEASUREMENT,
    UNIT_PERCENT,
    ICON_HUMIDITY,
    ICON_THERMOMETER,
)

from .. import levoit_ns, CONF_LEVOIT_ID, Levoit

DEPENDENCIES = ["levoit"]
CODEOWNERS = ["@eaconner"]

CONF_CURRENT_HUMIDITY = "current_humidity"
CONF_TARGET_HUMIDITY = "target_humidity"
CONF_TEMPERATURE = "temperature"

LevoitSensor = levoit_ns.class_("LevoitSensor", cg.Component, sensor.Sensor)
LevoitSensorPurpose = levoit_ns.enum("LevoitSensorPurpose")

CONFIG_SCHEMA = (
    cv.Schema({
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_CURRENT_HUMIDITY): sensor.sensor_schema(LevoitSensor, unit_of_measurement=UNIT_PERCENT, icon=ICON_HUMIDITY, accuracy_decimals=0, state_class=STATE_CLASS_MEASUREMENT),
        cv.Optional(CONF_TARGET_HUMIDITY): sensor.sensor_schema(LevoitSensor, unit_of_measurement=UNIT_PERCENT, icon=ICON_HUMIDITY, accuracy_decimals=0, state_class=STATE_CLASS_MEASUREMENT),
        cv.Optional(CONF_TEMPERATURE): sensor.sensor_schema(LevoitSensor, unit_of_measurement=UNIT_CELSIUS, icon=ICON_THERMOMETER, accuracy_decimals=1, state_class=STATE_CLASS_MEASUREMENT),
    })
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if config_current_humidity := config.get(CONF_CURRENT_HUMIDITY):
        var = await sensor.new_sensor(config_current_humidity, parent, LevoitSensorPurpose.CURRENT_HUMIDITY)
        await cg.register_component(var, config_current_humidity)

    if config_target_humidity := config.get(CONF_TARGET_HUMIDITY):
        var = await sensor.new_sensor(config_target_humidity, parent, LevoitSensorPurpose.TARGET_HUMIDITY)
        await cg.register_component(var, config_target_humidity)

    if config_temperature := config.get(CONF_TEMPERATURE):
        var = await sensor.new_sensor(config_temperature, parent, LevoitSensorPurpose.TEMPERATURE)
        await cg.register_component(var, config_temperature)