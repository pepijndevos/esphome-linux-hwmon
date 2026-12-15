#include "nvml.h"

#include <cmath>
#include <dlfcn.h>
#include <string>

#include "esphome/core/log.h"

namespace esphome::nvml {

static const char *const TAG = "nvml";

struct NvmlLib {
  int (*init)();
  int (*get_handle)(unsigned int, void **);
  int (*get_energy)(void *, unsigned long long *);
  int (*get_power)(void *, unsigned int *);
};

// Returns all null pointers if NVML is unavailable.
static NvmlLib load_nvml() {
  void *handle = dlopen("libnvidia-ml.so.1", RTLD_NOW | RTLD_LOCAL);
  if (handle == nullptr) {
    ESP_LOGE(TAG, "dlopen failed: %s", dlerror());
    return {};
  }

  NvmlLib lib;
  lib.init = reinterpret_cast<decltype(lib.init)>(dlsym(handle, "nvmlInit_v2"));
  lib.get_handle = reinterpret_cast<decltype(lib.get_handle)>(dlsym(handle, "nvmlDeviceGetHandleByIndex_v2"));
  lib.get_energy = reinterpret_cast<decltype(lib.get_energy)>(dlsym(handle, "nvmlDeviceGetTotalEnergyConsumption"));
  lib.get_power = reinterpret_cast<decltype(lib.get_power)>(dlsym(handle, "nvmlDeviceGetPowerUsage"));
  if (lib.init == nullptr || lib.get_handle == nullptr || lib.get_energy == nullptr || lib.get_power == nullptr) {
    ESP_LOGE(TAG, "NVML symbol lookup failed");
    return {};
  }

  int rc = lib.init();
  if (rc != 0) {
    ESP_LOGE(TAG, "nvmlInit_v2 failed: rc=%d", rc);
    return {};
  }
  return lib;
}

static const NvmlLib &nvml() {
  static const NvmlLib LIB = load_nvml();
  return LIB;
}

void NvmlSensor::setup() {
  if (nvml().get_handle == nullptr) {
    this->status_set_error(LOG_STR("NVML unavailable"));
    return;
  }

  int rc = nvml().get_handle(this->index_, &this->device_);
  if (rc != 0) {
    ESP_LOGE(TAG, "nvmlDeviceGetHandleByIndex_v2(%u) failed: rc=%d", this->index_, rc);
    this->device_ = nullptr;
    this->status_set_error(LOG_STR("NVML device lookup failed"));
  }
}

void NvmlSensor::dump_config() {
  ESP_LOGCONFIG(TAG,
                "NVML:\n"
                "  Index: %u",
                this->index_);
  LOG_UPDATE_INTERVAL(this);
  LOG_SENSOR("  ", "Energy", this->energy_sensor_);
  LOG_SENSOR("  ", "Power", this->power_sensor_);
}

void NvmlSensor::update() {
  if (this->device_ == nullptr)
    return;

  int failed_rc = 0;
  auto read = [&](auto get, auto &raw) {
    int rc = get(this->device_, &raw);
    if (rc != 0)
      failed_rc = rc;
    return rc == 0;
  };

  if (this->energy_sensor_ != nullptr) {
    unsigned long long mj;
    this->energy_sensor_->publish_state(read(nvml().get_energy, mj) ? mj / 3.6e9 : NAN);
  }
  if (this->power_sensor_ != nullptr) {
    unsigned int mw;
    this->power_sensor_->publish_state(read(nvml().get_power, mw) ? mw / 1e3f : NAN);
  }

  if (failed_rc == 0)
    this->status_clear_warning();
  else
    this->status_set_warning(
        ("GPU " + std::to_string(this->index_) + " read failed: rc=" + std::to_string(failed_rc)).c_str());
}

}  // namespace esphome::nvml
