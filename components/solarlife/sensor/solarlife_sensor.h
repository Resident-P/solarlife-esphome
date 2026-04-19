#pragma once

#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/solarlife/solarlife_component.h"

namespace esphome {
namespace solarlife {

class SolarlifeSensor : public sensor::Sensor, public Component {
 public:
  void set_parent(SolarlifeComponent *parent) { this->parent_ = parent; }
  void set_type(const std::string &type) { this->type_ = type; }

  void setup() override {
    if (this->parent_) {
      this->parent_->register_sensor(this, this->type_);
    }
  }

  void dump_config() override;

 protected:
  SolarlifeComponent *parent_{nullptr};
  std::string type_;
};

}  // namespace solarlife
}  // namespace esphome
