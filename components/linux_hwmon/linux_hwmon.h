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
  void set_scale(float scale) { this->scale_ = scale; }
  void set_idle_interval(uint32_t interval) { this->idle_interval_ = interval; }

  void setup() override;
  void update() override;
  void dump_config() override;

 protected:
  std::string device_;
  std::string attribute_;
  std::string path_;
  float scale_{1.0f};
  uint32_t idle_interval_{0};  // 0 = feature off
  uint32_t last_read_{0};
  float last_value_{0.0f};
  bool quiet_{false};  // last read moved <1%; throttle to idle_interval_
};

}  // namespace esphome::linux_hwmon
