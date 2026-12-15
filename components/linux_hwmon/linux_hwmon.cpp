#include "linux_hwmon.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>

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
  LOG_UPDATE_INTERVAL(this);
}

void LinuxHwmonSensor::update() {
  long long raw;
  int err = read_integer(this->path_, raw);
  // Runtime-suspended: the driver refuses the read instead of waking the device.
  const bool suspended = err == EBUSY || err == EPERM;
  if (err == 0 || suspended) {
    this->status_clear_warning();
    if (err == 0)
      this->publish_state(raw * this->scale_);
    else
      this->publish_state(this->attribute_.starts_with("power") ? 0.0f : NAN);
  } else {
    this->status_set_warning((this->device_ + "/" + this->attribute_ + ": " + strerror(err)).c_str());
    this->publish_state(NAN);
  }
}

}  // namespace esphome::linux_hwmon
