#pragma once

#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"

namespace esphome::nvml {

class NvmlSensor : public PollingComponent {
 public:
  void set_index(unsigned int index) { this->index_ = index; }
  void set_energy_sensor(sensor::Sensor *energy_sensor) { this->energy_sensor_ = energy_sensor; }

  void setup() override;
  void update() override;
  void dump_config() override;

 protected:
  unsigned int index_{0};
  void *device_{nullptr};
  sensor::Sensor *energy_sensor_{nullptr};
  bool error_logged_{false};
};

}  // namespace esphome::nvml
