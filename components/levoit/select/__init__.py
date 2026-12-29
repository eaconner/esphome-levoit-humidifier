import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import select
from esphome.const import (
    CONF_ID,
    ENTITY_CATEGORY_CONFIG,
)

from .. import levoit_ns, CONF_LEVOIT_ID, Levoit

DEPENDENCIES = ["levoit"]
CODEOWNERS = ["@eaconner"]

CONF_MIST_LEVEL = "mist_level"
CONF_WARM_LEVEL = "warm_level"

LevoitSelect = levoit_ns.class_("LevoitSelect", cg.Component, select.Select)
LevoitSelectPurpose = levoit_ns.enum("LevoitSelectPurpose", True)

CONFIG_SCHEMA = (
    cv.Schema({
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_MIST_LEVEL): select.select_schema(LevoitSelect, icon="mdi:format-line-spacing", entity_category=ENTITY_CATEGORY_CONFIG),
        cv.Optional(CONF_WARM_LEVEL): select.select_schema(LevoitSelect, icon="mdi:thermometer", entity_category=ENTITY_CATEGORY_CONFIG),
    })
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if config_mist_level := config.get(CONF_MIST_LEVEL):
        var = cg.new_Pvariable(config_mist_level[CONF_ID], parent, LevoitSelectPurpose.MIST_LEVEL)
        await select.register_select(var, config_mist_level, options=["1", "2", "3", "4", "5", "6", "7", "8", "9"])
        await cg.register_component(var, config_mist_level)

    if config_warm_level := config.get(CONF_WARM_LEVEL):
        var = cg.new_Pvariable(config_warm_level[CONF_ID], parent, LevoitSelectPurpose.WARM_LEVEL)
        await select.register_select(var, config_warm_level, options=["0", "1", "2", "3"])
        await cg.register_component(var, config_warm_level)