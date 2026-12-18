# esphome-linux-hwmon

ESPHome external components for the Linux `host` platform:

- **`linux_hwmon`** — reads sensors from `/sys/class/hwmon` matched by stable device symlink name.
- **`nvml`** — reads total GPU energy (kWh) and power (W) from `libnvidia-ml.so.1` via runtime `dlopen`.

Intended for reporting Linux GPU/system power, energy (via ESPHome's stock `integration` sensor),
temperatures, fans, voltages, currents, and frequencies to Home Assistant.

## Usage

```yaml
esphome:
  name: my-linux-host

host:
  mac_address: "02:00:00:00:00:01"

api:
  encryption:
    key: !secret api_key

preferences:
  flash_write_interval: 1min

external_components:
  - source: github://pepijndevos/esphome-linux-hwmon

sensor:
  - platform: linux_hwmon
    device: "0000:03:00.0"
    attribute: power1_average
    id: rx7600_power
    update_interval: 100ms
    internal: true

  - platform: integration
    sensor: rx7600_power
    name: "RX 7600 XT Energy"
    time_unit: h
    restore: true
    unit_of_measurement: kWh
    device_class: energy
    state_class: total_increasing
    accuracy_decimals: 4
    filters:
      - multiply: 0.001
      - throttle: 60s

  - platform: nvml
    index: 0
    energy:
      name: "RTX 5000 Energy"
```

## Platforms

### `linux_hwmon`

Resolves `device` at setup by matching the basename of `readlink(/sys/class/hwmon/hwmon*/device)`,
so `hwmonN` renumbering across boots is never an issue.

List available devices and attributes on a machine:

```sh
for h in /sys/class/hwmon/hwmon*; do
  printf '%s -> %s (%s)\n' "$h" "$(basename "$(readlink "$h/device" 2>/dev/null)")" "$(cat "$h/name")"
done
```

Configuration options:

- `device` (**Required**): basename of the `device` symlink target (e.g. `"0000:03:00.0"`, `"0000:00:18.3"`, `"nvme1"`, `"12-0051"`).
- `attribute` (**Required**): hwmon sysfs file name (e.g. `power1_average`, `temp1_input`, `fan1_input`).
- `scale` (*Optional*): multiplier applied to the raw integer value.
- `update_interval` (*Optional*, default `60s`): polling interval.
- `idle_interval` (*Optional*): must be strictly greater than `update_interval`. A read is *quiet*
  when the value moved less than 1% since the previous read. While quiet, reads are throttled to at
  most every `idle_interval`; a move of 1% or more snaps straight back to `update_interval`. This
  lets an idle amdgpu runtime-suspend (keep it above the driver's `autosuspend_delay_ms`, 5 s) and
  stops fast polling of a loaded-but-idle process. Trade-off: during a steady load samples are
  `idle_interval` apart, so short transitions can be missed and energy is approximate — the error is
  bounded by `idle_interval`, which is fine when you don't need to count every watt.
- All standard ESPHome sensor options (`name`, `unit_of_measurement`, `device_class`, `state_class`, `accuracy_decimals`, `filters`, `internal`, ...).

Default scaling and metadata are derived from the kernel hwmon ABI prefix (`freq` is an amdgpu
extension, not part of the core hwmon ABI) and can be overridden in YAML:

| Prefix   | Raw unit | Scale  | Unit | `device_class` | `state_class`      | `EBUSY` behavior |
|----------|----------|--------|------|----------------|--------------------|------------------|
| `power`  | µW       | `1e-6` | `W`  | `power`        | `measurement`      | `0` (suspended)  |
| `temp`   | m°C      | `1e-3` | `°C` | `temperature`  | `measurement`      | `NAN`            |
| `in`     | mV       | `1e-3` | `V`  | `voltage`      | `measurement`      | `NAN`            |
| `curr`   | mA       | `1e-3` | `A`  | `current`      | `measurement`      | `NAN`            |
| `energy` | µJ       | `1e-6` | `J`  | `energy`       | `total_increasing` | `NAN`            |
| `fan`    | RPM      | `1`    | `RPM`| *(none)*       | `measurement`      | `NAN`            |
| `freq`   | Hz       | `1e-6` | `MHz`| `frequency`    | `measurement`      | `NAN`            |

On `amdgpu`, runtime-suspended GPUs return `EBUSY` instead of waking the card; `power*` sensors
publish `0 W` so energy integration stays accurate, while other attributes publish `NAN`. Missing
devices log an error at setup and publish `NAN`.

### `nvml`

Loads `libnvidia-ml.so.1` at runtime with `dlopen` (no link-time dependency on CUDA/NVML) and reads
`nvmlDeviceGetTotalEnergyConsumption` (mJ → kWh) and `nvmlDeviceGetPowerUsage` (mW → W; the raw
reading, instantaneous on Turing and older, a 1 s average on Ampere and newer). If the library is
absent or NVML fails, it logs an error and the sensors stay unknown.

Configuration options:

- `index` (*Optional*, default `0`): NVML GPU index.
- `update_interval` (*Optional*, default `60s`): polling interval.
- `energy` (*Optional*): sensor configuration (defaults: `kWh`, `device_class: energy`, `state_class: total_increasing`, `accuracy_decimals: 4`).
- `power` (*Optional*): sensor configuration (defaults: `W`, `device_class: power`, `state_class: measurement`, `accuracy_decimals: 1`).

At least one of `energy` and `power` is required.

## Energy chart for a PR description

`tools/energy_today.py` prints a Mermaid bar chart of today's kWh per Home Assistant energy sensor
(from HA's 5-minute statistics), ready to paste into a GitHub PR description:

```sh
HASS_TOKEN=... tools/energy_today.py "☀️ Solar=sensor.solar_energy" "RTX 5000=sensor.rtx_5000_energy"
```

## Building the example

```sh
uvx esphome config examples/pepijn-arch.yaml
uvx esphome compile examples/pepijn-arch.yaml
```

See [examples/pepijn-arch.yaml](examples/pepijn-arch.yaml) for a complete multi-GPU configuration.

## License

MIT — see [LICENSE](LICENSE).
