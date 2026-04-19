#pragma once

#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "../solarlife_component.h"

namespace esphome {
namespace solarlife {

class SolarlifeSensor : public sensor::Sensor, public Component {
 public:
  void set_parent(SolarlifeComponent *parent) { this->parent_ = parent; }
  void set_type(const std::string &type) { this->type_ = type; }
  void setup() override;
  void dump_config() override;

 protected:
  SolarlifeComponent *parent_{nullptr};
  std::string type_;
};

}  // namespace solarlife
}  // namespace esphome
