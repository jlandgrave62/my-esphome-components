import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID

DEPENDENCIES = ["display", "wifi"]

dynamic_jpeg_ns = cg.esphome_ns.namespace("dynamic_jpeg")
DynamicJpegReceiver = dynamic_jpeg_ns.class_("DynamicJpegReceiver", cg.Component)

CONFIG_SCHEMA = cv.Schema({
    cv.Required(CONF_ID): cv.declare_id(DynamicJpegReceiver),
}).extend(cv.COMPONENT_SCHEMA)

def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    yield cg.register_component(var, config)
    # Automatically pull Bodmer's hardware-optimized JPEG engine
    cg.add_library("Bodmer/TJpg_Decoder", "1.1.0")
