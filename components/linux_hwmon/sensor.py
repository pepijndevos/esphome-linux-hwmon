from dataclasses import dataclass
import re

import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_ACCURACY_DECIMALS,
    CONF_ATTRIBUTE,
    CONF_DEVICE,
    CONF_DEVICE_CLASS,
    CONF_STATE_CLASS,
    CONF_UNIT_OF_MEASUREMENT,
    DEVICE_CLASS_CURRENT,
    DEVICE_CLASS_ENERGY,
    DEVICE_CLASS_FREQUENCY,
    DEVICE_CLASS_POWER,
    DEVICE_CLASS_TEMPERATURE,
    DEVICE_CLASS_VOLTAGE,
    PLATFORM_HOST,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_AMPERE,
    UNIT_CELSIUS,
    UNIT_REVOLUTIONS_PER_MINUTE,
    UNIT_VOLT,
    UNIT_WATT,
)
from esphome.types import ConfigType

CONF_SCALE = "scale"

linux_hwmon_ns = cg.esphome_ns.namespace("linux_hwmon")
LinuxHwmonSensor = linux_hwmon_ns.class_(
    "LinuxHwmonSensor", sensor.Sensor, cg.PollingComponent
)


@dataclass(frozen=True)
class AttributeSpec:
    scale: float
    unit: str
    device_class: str | None
    state_class: str
    accuracy_decimals: int
    ebusy_as_zero: bool = False


ATTRIBUTE_SPECS: dict[str, AttributeSpec] = {
    "power": AttributeSpec(1e-6, UNIT_WATT, DEVICE_CLASS_POWER, STATE_CLASS_MEASUREMENT, 1, True),
    "temp": AttributeSpec(1e-3, UNIT_CELSIUS, DEVICE_CLASS_TEMPERATURE, STATE_CLASS_MEASUREMENT, 1),
    "in": AttributeSpec(1e-3, UNIT_VOLT, DEVICE_CLASS_VOLTAGE, STATE_CLASS_MEASUREMENT, 3),
    "curr": AttributeSpec(1e-3, UNIT_AMPERE, DEVICE_CLASS_CURRENT, STATE_CLASS_MEASUREMENT, 3),
    "energy": AttributeSpec(1e-6, "J", DEVICE_CLASS_ENERGY, STATE_CLASS_TOTAL_INCREASING, 2),
    "fan": AttributeSpec(1.0, UNIT_REVOLUTIONS_PER_MINUTE, None, STATE_CLASS_MEASUREMENT, 0),
    "freq": AttributeSpec(1e-6, "MHz", DEVICE_CLASS_FREQUENCY, STATE_CLASS_MEASUREMENT, 0),
}

_ATTR_RE = re.compile(r"^([a-z]+)\d+_[a-z0-9_]+$")


def _lookup_spec(attribute: str) -> AttributeSpec:
    match = _ATTR_RE.match(attribute)
    if match is None or match.group(1) not in ATTRIBUTE_SPECS:
        valid = ", ".join(sorted(ATTRIBUTE_SPECS))
        raise cv.Invalid(
            f"Unsupported hwmon attribute '{attribute}'; expected prefix in ({valid}) "
            "followed by channel number and suffix (e.g. power1_average, temp1_input)",
            path=[CONF_ATTRIBUTE],
        )
    return ATTRIBUTE_SPECS[match.group(1)]


def _apply_attribute_defaults(config: ConfigType) -> ConfigType:
    if not isinstance(config, dict) or not isinstance(config.get(CONF_ATTRIBUTE), str):
        return config
    spec = _lookup_spec(config[CONF_ATTRIBUTE])
    config = dict(config)
    config.setdefault(CONF_SCALE, spec.scale)
    config.setdefault(CONF_UNIT_OF_MEASUREMENT, spec.unit)
    if spec.device_class is not None:
        config.setdefault(CONF_DEVICE_CLASS, spec.device_class)
    config.setdefault(CONF_STATE_CLASS, spec.state_class)
    config.setdefault(CONF_ACCURACY_DECIMALS, spec.accuracy_decimals)
    return config


CONFIG_SCHEMA = cv.All(
    cv.only_on([PLATFORM_HOST]),
    _apply_attribute_defaults,
    sensor.sensor_schema(LinuxHwmonSensor)
    .extend(
        {
            cv.Required(CONF_DEVICE): cv.string_strict,
            cv.Required(CONF_ATTRIBUTE): cv.string_strict,
            cv.Optional(CONF_SCALE): cv.float_,
        }
    )
    .extend(cv.polling_component_schema("60s")),
)


async def to_code(config: ConfigType) -> None:
    var = await sensor.new_sensor(config)
    await cg.register_component(var, config)
    spec = _lookup_spec(config[CONF_ATTRIBUTE])
    cg.add(var.set_device(config[CONF_DEVICE]))
    cg.add(var.set_attribute(config[CONF_ATTRIBUTE]))
    cg.add(var.set_scale(config[CONF_SCALE]))
    cg.add(var.set_ebusy_as_zero(spec.ebusy_as_zero))
