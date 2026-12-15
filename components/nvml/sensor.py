import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_ENERGY,
    CONF_ID,
    CONF_INDEX,
    DEVICE_CLASS_ENERGY,
    PLATFORM_HOST,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_KILOWATT_HOURS,
)
from esphome.types import ConfigType

nvml_ns = cg.esphome_ns.namespace("nvml")
NvmlSensor = nvml_ns.class_("NvmlSensor", cg.PollingComponent)

CONFIG_SCHEMA = cv.All(
    cv.only_on([PLATFORM_HOST]),
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(NvmlSensor),
            cv.Optional(CONF_INDEX, default=0): cv.int_range(min=0),
            cv.Required(CONF_ENERGY): sensor.sensor_schema(
                unit_of_measurement=UNIT_KILOWATT_HOURS,
                accuracy_decimals=4,
                device_class=DEVICE_CLASS_ENERGY,
                state_class=STATE_CLASS_TOTAL_INCREASING,
            ),
        }
    ).extend(cv.polling_component_schema("60s")),
)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_index(config[CONF_INDEX]))
    sens = await sensor.new_sensor(config[CONF_ENERGY])
    cg.add(var.set_energy_sensor(sens))
