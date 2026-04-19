#pragma once

#include "esphome/components/ble_client/ble_client.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"
#include <vector>
#include <map>
#include <string>

namespace esphome {
namespace solarlife {

class SolarlifeComponent : public ble_client::BLEClientNode, public Component {
 public:
  void setup() override;
  void loop() override;
  void gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                           esp_ble_gattc_cb_param_t *param) override;

  void set_update_interval(uint32_t interval_ms) { this->update_interval_ms_ = interval_ms; }
  void register_sensor(sensor::Sensor *sensor, const std::string &type);
  float get_setup_priority() const override { return setup_priority::DATA; }

 protected:
  void send_request_();
  void parse_response_(const uint8_t *data, uint16_t len);
  static uint16_t crc16_modbus_(const uint8_t *data, size_t len);
  void publish_state_(const std::string &type, float value);

  uint16_t char_write_handle_{0};
  uint16_t char_notify_handle_{0};
  bool connected_{false};
  uint32_t last_request_time_{0};
  uint32_t update_interval_ms_{10000};  // 10 seconds default
  std::vector<uint8_t> buffer_;
  int expected_length_{0};
  uint32_t last_fragment_time_{0};
  std::map<std::string, sensor::Sensor *> sensors_;
};

}  // namespace solarlife
}  // namespace esphome
