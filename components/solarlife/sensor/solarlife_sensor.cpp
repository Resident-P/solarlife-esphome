#include "solarlife_sensor.h"
#include "esphome/core/log.h"

namespace esphome {
namespace solarlife {

static const char *const TAG = "solarlife.sensor";

void SolarlifeSensor::setup() {
  if (this->parent_) {
    this->parent_->register_sensor(this, this->type_);
  }
}

void SolarlifeSensor::dump_config() {
  LOG_SENSOR("", "Solarlife Sensor", this);
  ESP_LOGCONFIG(TAG, "  Type: %s", this->type_.c_str());
}

}  // namespace solarlife
}  // namespace esphome
