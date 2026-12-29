import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch
from esphome.const import (
    CONF_ID,
    CONF_POWER,
    ICON_POWER,
    ICON_BRIGHTNESS_5,
    ICON_LIGHTBULB,
    ICON_TIMER,
)

from .. import levoit_ns, CONF_LEVOIT_ID, Levoit

DEPENDENCIES = ["levoit"]
CODEOWNERS = ["@eaconner"]

CONF_DISPLAY_ON = "display_on"
CONF_RGB_LIGHT_ON = "rgb_light_on"
CONF_AUTO_OFF = "auto_off"

LevoitSwitch = levoit_ns.class_("LevoitSwitch", switch.Switch, cg.Component)
LevoitSwitchPurpose = levoit_ns.enum("LevoitSwitchPurpose")

CONFIG_SCHEMA = (
    cv.Schema({
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_POWER): switch.switch_schema(LevoitSwitch, icon=ICON_POWER),
        cv.Optional(CONF_DISPLAY_ON): switch.switch_schema(LevoitSwitch, icon=ICON_BRIGHTNESS_5),
        cv.Optional(CONF_RGB_LIGHT_ON): switch.switch_schema(LevoitSwitch, icon=ICON_LIGHTBULB),
        cv.Optional(CONF_AUTO_OFF): switch.switch_schema(LevoitSwitch, icon=ICON_TIMER),
    })
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if config_power := config.get(CONF_POWER):
        var = await switch.new_switch(config_power, parent, LevoitSwitchPurpose.MASTER_POWER)
        await cg.register_component(var, config_power)

    if config_display_on := config.get(CONF_DISPLAY_ON):
        var = await switch.new_switch(config_display_on, parent, LevoitSwitchPurpose.DISPLAY_ON)
        await cg.register_component(var, config_display_on)

    if config_rgb_light_on := config.get(CONF_RGB_LIGHT_ON):
        var = await switch.new_switch(config_rgb_light_on, parent, LevoitSwitchPurpose.RGB_LIGHT_ON)
        await cg.register_component(var, config_rgb_light_on)

    if config_auto_off := config.get(CONF_AUTO_OFF):
        var = await switch.new_switch(config_auto_off, parent, LevoitSwitchPurpose.AUTO_OFF)
        await cg.register_component(var, config_auto_off)