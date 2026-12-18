#include "linux_hwmon.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::linux_hwmon {

static const char *const TAG = "linux_hwmon";

static std::string find_hwmon_dir(const std::string &device) {
  std::error_code ec;
  for (const auto &entry : std::filesystem::directory_iterator("/sys/class/hwmon", ec)) {
    std::error_code link_ec;
    auto target = std::filesystem::read_symlink(entry.path() / "device", link_ec);
    if (!link_ec && target.filename() == device)
      return entry.path();
  }
  return "";
}

// Returns 0 or an errno value.
static int read_integer(const std::string &path, long long &value) {
  FILE *file = fopen(path.c_str(), "r");
  if (file == nullptr)
    return errno;
  errno = 0;
  bool ok = fscanf(file, "%lld", &value) == 1;
  int err = errno != 0 ? errno : EINVAL;
  fclose(file);
  return ok ? 0 : err;
}

void LinuxHwmonSensor::setup() {
  std::string dir = find_hwmon_dir(this->device_);
  if (dir.empty()) {
    ESP_LOGE(TAG, "hwmon device '%s' not found", this->device_.c_str());
  } else {
    this->path_ = dir + "/" + this->attribute_;
  }
}

void LinuxHwmonSensor::dump_config() {
  LOG_SENSOR("", "Linux Hwmon", this);
  ESP_LOGCONFIG(TAG,
                "  Device: %s\n"
                "  Attribute: %s\n"
                "  Path: %s",
                this->device_.c_str(), this->attribute_.c_str(), this->path_.c_str());
  if (this->idle_interval_ != 0)
    ESP_LOGCONFIG(TAG, "  Idle interval: %u ms", this->idle_interval_);
  LOG_UPDATE_INTERVAL(this);
}

void LinuxHwmonSensor::update() {
  // Reads of an awake amdgpu reset its runtime-autosuspend timer, so throttle reads while the
  // value is stable: nothing is moving, so fast polling only buys noise and blocks suspension.
  if (this->idle_interval_ != 0 && this->quiet_ && millis() - this->last_read_ < this->idle_interval_)
    return;
  this->last_read_ = millis();
  long long raw;
  int err = read_integer(this->path_, raw);
  if (err == 0) {
    float value = raw * this->scale_;
    // Quiet means the value moved less than 1% since the previous read. Zero is quiet only
    // against zero, so waking up from an idle 0 W counts as a change.
    this->quiet_ = this->last_value_ == 0.0f
                       ? value == 0.0f
                       : std::abs(value - this->last_value_) < 0.01f * std::abs(this->last_value_);
    this->last_value_ = value;
    this->status_clear_warning();
    this->publish_state(value);
  } else if (err == EBUSY || err == EPERM) {
    // Runtime-suspended: the driver refuses the read instead of waking the device. A suspended
    // card is idle by definition, so stay quiet and keep polling slowly.
    this->quiet_ = true;
    this->status_clear_warning();
    this->publish_state(this->attribute_.starts_with("power") ? 0.0f : NAN);
  } else {
    this->status_set_warning((this->device_ + "/" + this->attribute_ + ": " + strerror(err)).c_str());
    this->publish_state(NAN);
  }
}

}  // namespace esphome::linux_hwmon
