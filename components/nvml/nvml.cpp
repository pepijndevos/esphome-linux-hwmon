#include "nvml.h"

#include <cmath>
#include <dlfcn.h>

#include "esphome/core/log.h"

namespace esphome::nvml {

static const char *const TAG = "nvml";

using NvmlInitFn = int (*)();
using NvmlGetHandleFn = int (*)(unsigned int, void **);
using NvmlGetEnergyFn = int (*)(void *, unsigned long long *);

struct NvmlLib {
  bool tried{false};
  bool ready{false};
  NvmlGetHandleFn get_handle{nullptr};
  NvmlGetEnergyFn get_energy{nullptr};
};

static NvmlLib &nvml_lib() {
  static NvmlLib lib;
  if (lib.tried)
    return lib;
  lib.tried = true;

  void *handle = dlopen("libnvidia-ml.so.1", RTLD_NOW | RTLD_LOCAL);
  if (handle == nullptr) {
    ESP_LOGE(TAG, "dlopen(libnvidia-ml.so.1) failed: %s", dlerror());
    return lib;
  }

  auto init = reinterpret_cast<NvmlInitFn>(dlsym(handle, "nvmlInit_v2"));
  lib.get_handle = reinterpret_cast<NvmlGetHandleFn>(dlsym(handle, "nvmlDeviceGetHandleByIndex_v2"));
  lib.get_energy = reinterpret_cast<NvmlGetEnergyFn>(dlsym(handle, "nvmlDeviceGetTotalEnergyConsumption"));
  if (init == nullptr || lib.get_handle == nullptr || lib.get_energy == nullptr) {
    ESP_LOGE(TAG, "NVML symbol lookup failed");
    dlclose(handle);
    return lib;
  }

  int rc = init();
  if (rc != 0) {
    ESP_LOGE(TAG, "nvmlInit_v2 failed: rc=%d", rc);
    dlclose(handle);
    return lib;
  }

  lib.ready = true;
  return lib;
}

void NvmlSensor::setup() {
  auto &lib = nvml_lib();
  if (!lib.ready)
    return;

  int rc = lib.get_handle(this->index_, &this->device_);
  if (rc != 0) {
    ESP_LOGE(TAG, "nvmlDeviceGetHandleByIndex_v2(%u) failed: rc=%d", this->index_, rc);
    this->device_ = nullptr;
  }
}

void NvmlSensor::dump_config() {
  ESP_LOGCONFIG(TAG, "NVML:");
  ESP_LOGCONFIG(TAG, "  Index: %u", this->index_);
  LOG_UPDATE_INTERVAL(this);
  LOG_SENSOR("  ", "Energy", this->energy_sensor_);
}

void NvmlSensor::update() {
  if (this->energy_sensor_ == nullptr)
    return;

  auto &lib = nvml_lib();
  if (!lib.ready || this->device_ == nullptr) {
    this->energy_sensor_->publish_state(NAN);
    return;
  }

  unsigned long long mj = 0;
  int rc = lib.get_energy(this->device_, &mj);
  if (rc != 0) {
    if (!this->error_logged_) {
      this->error_logged_ = true;
      ESP_LOGW(TAG, "nvmlDeviceGetTotalEnergyConsumption(%u) failed: rc=%d", this->index_, rc);
    }
    this->energy_sensor_->publish_state(NAN);
    return;
  }

  this->error_logged_ = false;
  this->energy_sensor_->publish_state(static_cast<float>(static_cast<double>(mj) / 3.6e9));
}

}  // namespace esphome::nvml
