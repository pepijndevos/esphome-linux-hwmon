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

static bool kfd_busy() {
  std::error_code ec;
  for (const auto &entry : std::filesystem::directory_iterator("/sys/class/kfd/kfd/proc", ec)) {
    (void) entry;
    return true;
  }
  return false;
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
  if (this->kfd_idle_interval_ != 0)
    ESP_LOGCONFIG(TAG, "  KFD idle interval: %u ms", this->kfd_idle_interval_);
  LOG_UPDATE_INTERVAL(this);
}

void LinuxHwmonSensor::update() {
  // Reads of an awake amdgpu reset its runtime-autosuspend timer, so throttle reads while idle (KFD processes hold the card awake anyway).
  if (this->kfd_idle_interval_ != 0 && !kfd_busy() && millis() - this->last_read_ < this->kfd_idle_interval_)
    return;
  this->last_read_ = millis();
  long long raw;
  int err = read_integer(this->path_, raw);
  if (err == 0) {
    this->status_clear_warning();
    this->publish_state(raw * this->scale_);
  } else if (err == EBUSY || err == EPERM) {
    // Runtime-suspended: the driver refuses the read instead of waking the device.
    this->status_clear_warning();
    this->publish_state(this->attribute_.starts_with("power") ? 0.0f : NAN);
  } else {
    this->status_set_warning((this->device_ + "/" + this->attribute_ + ": " + strerror(err)).c_str());
    this->publish_state(NAN);
  }
}

}  // namespace esphome::linux_hwmon
