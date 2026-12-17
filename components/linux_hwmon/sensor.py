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
    CONF_UPDATE_INTERVAL,
    DEVICE_CLASS_CURRENT,
    DEVICE_CLASS_EMPTY,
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
CONF_KFD_IDLE_INTERVAL = "kfd_idle_interval"

linux_hwmon_ns = cg.esphome_ns.namespace("linux_hwmon")
LinuxHwmonSensor = linux_hwmon_ns.class_(
    "LinuxHwmonSensor", sensor.Sensor, cg.PollingComponent
)

DEFAULT_KEYS = (
    CONF_SCALE,
    CONF_UNIT_OF_MEASUREMENT,
    CONF_DEVICE_CLASS,
    CONF_STATE_CLASS,
    CONF_ACCURACY_DECIMALS,
)
DEFAULTS = {
    "power": (1e-6, UNIT_WATT, DEVICE_CLASS_POWER, STATE_CLASS_MEASUREMENT, 1),
    "temp": (1e-3, UNIT_CELSIUS, DEVICE_CLASS_TEMPERATURE, STATE_CLASS_MEASUREMENT, 1),
    "in": (1e-3, UNIT_VOLT, DEVICE_CLASS_VOLTAGE, STATE_CLASS_MEASUREMENT, 3),
    "curr": (1e-3, UNIT_AMPERE, DEVICE_CLASS_CURRENT, STATE_CLASS_MEASUREMENT, 3),
    "energy": (1e-6, "J", DEVICE_CLASS_ENERGY, STATE_CLASS_TOTAL_INCREASING, 0),
    "fan": (1.0, UNIT_REVOLUTIONS_PER_MINUTE, DEVICE_CLASS_EMPTY, STATE_CLASS_MEASUREMENT, 0),
    "freq": (1e-6, "MHz", DEVICE_CLASS_FREQUENCY, STATE_CLASS_MEASUREMENT, 0),
}


def _apply_defaults(config: ConfigType) -> ConfigType:
    attribute = config[CONF_ATTRIBUTE]
    match = re.fullmatch(
        r"([a-z]+)\d+_(input|average|cap|lcrit|crit|crit_hyst|min|max|max_hyst|lowest|highest|emergency|target)",
        attribute,
    )
    if match is None or match[1] not in DEFAULTS:
        raise cv.Invalid(
            f"Unsupported hwmon attribute '{attribute}'; expected a name like "
            f"power1_average with one of the prefixes {', '.join(DEFAULTS)}",
            path=[CONF_ATTRIBUTE],
        )
    return dict(zip(DEFAULT_KEYS, DEFAULTS[match[1]])) | config


def _check_kfd_idle(config: ConfigType) -> ConfigType:
    if CONF_KFD_IDLE_INTERVAL in config:
        update_interval = config.get(CONF_UPDATE_INTERVAL)
        if update_interval is not None and config[CONF_KFD_IDLE_INTERVAL] <= update_interval:
            raise cv.Invalid(
                "kfd_idle_interval must be strictly greater than update_interval",
                path=[CONF_KFD_IDLE_INTERVAL],
            )
    return config


CONFIG_SCHEMA = cv.All(
    cv.only_on([PLATFORM_HOST]),
    cv.Schema({cv.Required(CONF_ATTRIBUTE): cv.string_strict}, extra=cv.ALLOW_EXTRA),
    _apply_defaults,
    sensor.sensor_schema(LinuxHwmonSensor)
    .extend(
        {
            cv.Required(CONF_DEVICE): cv.All(cv.string_strict, cv.Length(min=1)),
            cv.Required(CONF_ATTRIBUTE): cv.string_strict,
            cv.Optional(CONF_SCALE): cv.float_,
            cv.Optional(CONF_KFD_IDLE_INTERVAL): cv.positive_time_period_milliseconds,
        }
    )
    .extend(cv.polling_component_schema("60s")),
    _check_kfd_idle,
)


async def to_code(config: ConfigType) -> None:
    var = await sensor.new_sensor(config)
    await cg.register_component(var, config)
    cg.add(var.set_device(config[CONF_DEVICE]))
    cg.add(var.set_attribute(config[CONF_ATTRIBUTE]))
    cg.add(var.set_scale(config[CONF_SCALE]))
    if CONF_KFD_IDLE_INTERVAL in config:
        cg.add(var.set_kfd_idle_interval(config[CONF_KFD_IDLE_INTERVAL].total_milliseconds))
