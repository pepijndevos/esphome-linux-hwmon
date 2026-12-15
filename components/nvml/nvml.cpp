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
  if (lib.init == nullptr || lib.get_handle == nullptr || lib.get_energy == nullptr) {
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
}

void NvmlSensor::update() {
  float energy = NAN;
  if (this->device_ != nullptr) {
    unsigned long long mj;
    int rc = nvml().get_energy(this->device_, &mj);
    if (rc == 0) {
      this->status_clear_warning();
      energy = mj / 3.6e9;
    } else {
      this->status_set_warning(
          ("GPU " + std::to_string(this->index_) + " energy read failed: rc=" + std::to_string(rc)).c_str());
    }
  }
  this->energy_sensor_->publish_state(energy);
}

}  // namespace esphome::nvml
