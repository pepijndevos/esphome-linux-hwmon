#pragma once

#include <string>
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"

namespace esphome::linux_hwmon {

class LinuxHwmonSensor : public sensor::Sensor, public PollingComponent {
 public:
  void set_device(const std::string &device) { this->device_ = device; }
  void set_attribute(const std::string &attribute) { this->attribute_ = attribute; }
  void set_scale(float scale) { this->scale_ = scale; }

  void setup() override;
  void update() override;
  void dump_config() override;

 protected:
  std::string device_;
  std::string attribute_;
  std::string path_;
  float scale_{1.0f};
};

}  // namespace esphome::linux_hwmon
