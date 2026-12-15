#pragma once

#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"

namespace esphome::nvml {

class NvmlSensor : public PollingComponent {
  SUB_SENSOR(energy)
  SUB_SENSOR(power)

 public:
  void set_index(unsigned int index) { this->index_ = index; }

  void setup() override;
  void update() override;
  void dump_config() override;

 protected:
  unsigned int index_{0};
  void *device_{nullptr};
};

}  // namespace esphome::nvml
