import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_ENERGY,
    CONF_ID,
    CONF_INDEX,
    CONF_POWER,
    DEVICE_CLASS_ENERGY,
    DEVICE_CLASS_POWER,
    PLATFORM_HOST,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_KILOWATT_HOURS,
    UNIT_WATT,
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
            cv.Optional(CONF_ENERGY): sensor.sensor_schema(
                unit_of_measurement=UNIT_KILOWATT_HOURS,
                accuracy_decimals=4,
                device_class=DEVICE_CLASS_ENERGY,
                state_class=STATE_CLASS_TOTAL_INCREASING,
            ),
            cv.Optional(CONF_POWER): sensor.sensor_schema(
                unit_of_measurement=UNIT_WATT,
                accuracy_decimals=1,
                device_class=DEVICE_CLASS_POWER,
                state_class=STATE_CLASS_MEASUREMENT,
            ),
        }
    ).extend(cv.polling_component_schema("60s")),
    cv.has_at_least_one_key(CONF_ENERGY, CONF_POWER),
)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_index(config[CONF_INDEX]))
    if energy := config.get(CONF_ENERGY):
        cg.add(var.set_energy_sensor(await sensor.new_sensor(energy)))
    if power := config.get(CONF_POWER):
        cg.add(var.set_power_sensor(await sensor.new_sensor(power)))
