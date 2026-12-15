#include "linux_hwmon.h"

#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::linux_hwmon {

static const char *const TAG = "linux_hwmon";
static constexpr uint32_t WARN_INTERVAL_MS = 60000;

static std::string resolve_hwmon_path(const std::string &device, const std::string &attribute) {
  DIR *dir = opendir("/sys/class/hwmon");
  if (dir == nullptr) {
    ESP_LOGE(TAG, "Failed to open /sys/class/hwmon: %s", strerror(errno));
    return "";
  }

  std::string fallback;
  std::string matched;
  char target[PATH_MAX];

  while (dirent *ent = readdir(dir)) {
    if (std::strncmp(ent->d_name, "hwmon", 5) != 0)
      continue;

    std::string base_dir = std::string("/sys/class/hwmon/") + ent->d_name;
    std::string link = base_dir + "/device";
    ssize_t len = readlink(link.c_str(), target, sizeof(target) - 1);
    if (len <= 0)
      continue;
    target[len] = '\0';

    const char *slash = std::strrchr(target, '/');
    const char *name = slash != nullptr ? slash + 1 : target;
    if (device != name)
      continue;

    std::string candidate = base_dir + "/" + attribute;
    if (access(candidate.c_str(), F_OK) == 0) {
      matched = std::move(candidate);
      break;
    }
    if (fallback.empty())
      fallback = std::move(candidate);
  }

  closedir(dir);
  return matched.empty() ? fallback : matched;
}

void LinuxHwmonSensor::setup() {
  this->path_ = resolve_hwmon_path(this->device_, this->attribute_);
  if (this->path_.empty()) {
    ESP_LOGE(TAG, "hwmon device '%s' not found", this->device_.c_str());
  } else if (access(this->path_.c_str(), F_OK) != 0) {
    ESP_LOGE(TAG, "hwmon attribute '%s' not found at %s", this->attribute_.c_str(), this->path_.c_str());
  }
}

void LinuxHwmonSensor::dump_config() {
  LOG_SENSOR("", "Linux Hwmon", this);
  ESP_LOGCONFIG(TAG, "  Device: %s", this->device_.c_str());
  ESP_LOGCONFIG(TAG, "  Attribute: %s", this->attribute_.c_str());
  ESP_LOGCONFIG(TAG, "  Path: %s", this->path_.empty() ? "<not found>" : this->path_.c_str());
  LOG_UPDATE_INTERVAL(this);
}

void LinuxHwmonSensor::warn_rate_limited_(const char *reason) {
  uint32_t now = millis();
  if (!this->warned_ || (now - this->last_warn_ms_) >= WARN_INTERVAL_MS) {
    this->warned_ = true;
    this->last_warn_ms_ = now;
    ESP_LOGW(TAG, "Failed to read %s: %s", this->path_.c_str(), reason);
  }
}

void LinuxHwmonSensor::update() {
  if (this->path_.empty()) {
    this->publish_state(NAN);
    return;
  }

  int fd = open(this->path_.c_str(), O_RDONLY);
  if (fd < 0) {
    int err = errno;
    if (err == EBUSY) {
      this->publish_state(this->ebusy_as_zero_ ? 0.0f : NAN);
    } else {
      this->warn_rate_limited_(strerror(err));
      this->publish_state(NAN);
    }
    return;
  }

  char buf[64];
  ssize_t n = read(fd, buf, sizeof(buf) - 1);
  int err = errno;
  close(fd);

  if (n <= 0) {
    if (n < 0 && err == EBUSY) {
      this->publish_state(this->ebusy_as_zero_ ? 0.0f : NAN);
    } else {
      this->warn_rate_limited_(n < 0 ? strerror(err) : "empty read");
      this->publish_state(NAN);
    }
    return;
  }

  buf[n] = '\0';
  char *end = nullptr;
  errno = 0;
  long long raw = std::strtoll(buf, &end, 10);
  if (end == buf || errno == ERANGE) {
    this->warn_rate_limited_("invalid integer");
    this->publish_state(NAN);
    return;
  }

  this->warned_ = false;
  this->publish_state(static_cast<float>(static_cast<double>(raw) * this->scale_));
}

}  // namespace esphome::linux_hwmon
