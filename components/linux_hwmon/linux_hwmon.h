#pragma once

#include <cstdint>
#include <string>
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/component.h"

namespace esphome::linux_hwmon {

class LinuxHwmonSensor : public sensor::Sensor, public PollingComponent {
 public:
  void set_device(const std::string &device) { this->device_ = device; }
  void set_attribute(const std::string &attribute) { this->attribute_ = attribute; }
  void set_scale(double scale) { this->scale_ = scale; }
  void set_ebusy_as_zero(bool ebusy_as_zero) { this->ebusy_as_zero_ = ebusy_as_zero; }

  void setup() override;
  void update() override;
  void dump_config() override;

 protected:
  void warn_rate_limited_(const char *reason);

  std::string device_;
  std::string attribute_;
  std::string path_;
  double scale_{1.0};
  bool ebusy_as_zero_{false};
  bool warned_{false};
  uint32_t last_warn_ms_{0};
};

}  // namespace esphome::linux_hwmon
