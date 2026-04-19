#include "solarlife_component.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#include "esphome/core/log.h"
#include <esp_gattc_api.h>
#include <esp_err.h>

namespace esphome {
namespace solarlife {

static const char *const TAG = "solarlife";

void SolarlifeComponent::setup() {
  ESP_LOGI(TAG, "Setting up Solarlife component for %s", this->parent()->address_str());
}

void SolarlifeComponent::update() {
  if (this->connected_ && this->char_write_handle_ != 0 && this->notifications_enabled_) {
    this->send_request_();
  }
}

void SolarlifeComponent::gattc_event_handler(esp_gattc_cb_event_t event,
                                             esp_gatt_if_t gattc_if,
                                             esp_ble_gattc_cb_param_t *param) {
  switch (event) {
    case ESP_GATTC_OPEN_EVT:
      if (param->open.status == ESP_GATT_OK) {
        ESP_LOGI(TAG, "Connected to MPPT");
        this->connected_ = true;
      }
      break;

    case ESP_GATTC_DISCONNECT_EVT:
      ESP_LOGI(TAG, "Disconnected from MPPT");
      this->connected_ = false;
      this->notifications_enabled_ = false;
      this->char_write_handle_ = 0;
      this->char_notify_handle_ = 0;
      break;

    case ESP_GATTC_SEARCH_CMPL_EVT: {
      // Находим характеристику для уведомлений (0xFF01)
      auto *chr_notify = this->parent()->get_characteristic(
          esp32_ble_tracker::ESPBTUUID::from_raw("0000ff00-0000-1000-8000-00805f9b34fb"),
          esp32_ble_tracker::ESPBTUUID::from_raw("0000ff01-0000-1000-8000-00805f9b34fb"));
      if (chr_notify) {
        this->char_notify_handle_ = chr_notify->handle;
        // Получаем дескриптор CCCD
        auto *cccd = this->parent()->get_config_descriptor(chr_notify->handle);
        if (cccd) {
          uint8_t value[] = {0x01, 0x00};
          // Прямой вызов ESP-IDF для записи в дескриптор
          esp_err_t err = esp_ble_gattc_write_char(
              this->parent()->get_gattc_if(),
              this->parent()->get_conn_id(),
              cccd->handle,
              sizeof(value),
              value,
              ESP_GATT_WRITE_TYPE_RSP,
              ESP_GATT_AUTH_REQ_NONE);
          if (err == ESP_OK) {
            this->notifications_enabled_ = true;
            ESP_LOGD(TAG, "Enabled notifications on 0xFF01 via CCCD (low-level)");
          } else {
            ESP_LOGW(TAG, "Failed to enable notifications: %s", esp_err_to_name(err));
          }
        } else {
          ESP_LOGW(TAG, "CCCD descriptor not found for 0xFF01");
        }
      }

      // Находим характеристику для записи (0xFF02)
      auto *chr_write = this->parent()->get_characteristic(
          esp32_ble_tracker::ESPBTUUID::from_raw("0000ff00-0000-1000-8000-00805f9b34fb"),
          esp32_ble_tracker::ESPBTUUID::from_raw("0000ff02-0000-1000-8000-00805f9b34fb"));
      if (chr_write) {
        this->char_write_handle_ = chr_write->handle;
        ESP_LOGD(TAG, "Found write characteristic 0xFF02");
      }

      this->send_request_();
      break;
    }


    case ESP_GATTC_NOTIFY_EVT:
      if (param->notify.handle == this->char_notify_handle_) {
        this->parse_response_(param->notify.value, param->notify.value_len);
      }
      break;

    default:
      break;
  }
}

void SolarlifeComponent::send_request_() {
  if (!this->connected_ || this->char_write_handle_ == 0)
    return;

  std::vector<uint8_t> cmd = {0x01, 0x04, 0x30, 0x00, 0x00, 0x7C};
  uint16_t crc = crc16_modbus_(cmd.data(), cmd.size());
  cmd.push_back(crc & 0xFF);
  cmd.push_back((crc >> 8) & 0xFF);

  auto *chr_write = this->parent()->get_characteristic(this->char_write_handle_);
  if (chr_write) {
    chr_write->write_value(cmd.data(), cmd.size(), ESP_GATT_WRITE_TYPE_NO_RSP);
    ESP_LOGD(TAG, "Modbus request sent");
  } else {
    ESP_LOGW(TAG, "Write characteristic not found");
  }
}

uint16_t SolarlifeComponent::crc16_modbus_(const uint8_t *data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; ++i) {
    crc ^= data[i];
    for (int j = 0; j < 8; ++j) {
      if (crc & 0x0001) {
        crc = (crc >> 1) ^ 0xA001;
      } else {
        crc = crc >> 1;
      }
    }
  }
  return crc;
}

void SolarlifeComponent::parse_response_(const uint8_t *data, uint16_t len) {
  if (len == 0)
    return;

  std::vector<uint8_t> fragment(data, data + len);
  uint32_t now = millis();

  if (fragment.size() >= 2 && fragment[0] == 0x01 && fragment[1] == 0x04) {
    this->buffer_.clear();
    if (fragment.size() >= 3) {
      this->expected_length_ = fragment[2];
      ESP_LOGD(TAG, "New frame, expected data length: %d", this->expected_length_);
    }
    this->last_fragment_time_ = now;
  }

  this->buffer_.insert(this->buffer_.end(), fragment.begin(), fragment.end());

  if (this->buffer_.size() >= 5) {
    int data_len = this->buffer_[2];
    int expected_total = data_len + 5;

    if (this->buffer_.size() >= expected_total) {
      uint16_t crc_calc = crc16_modbus_(this->buffer_.data(), expected_total - 2);
      uint16_t crc_recv = this->buffer_[expected_total - 2] | (this->buffer_[expected_total - 1] << 8);

      if (crc_calc == crc_recv) {
        uint8_t *data_ptr = this->buffer_.data() + 3;
        int num_regs = data_len / 2;

        for (int i = 0; i < num_regs; i++) {
          uint16_t reg_addr = 0x3000 + i;
          int16_t raw = (data_ptr[i * 2] << 8) | data_ptr[i * 2 + 1];

          switch (reg_addr) {
            case 0x3046: publish_state_("battery_voltage", raw / 100.0f); break;
            case 0x3047: publish_state_("battery_current", raw / 100.0f); break;
            case 0x304a: publish_state_("load_voltage", raw / 100.0f); break;
            case 0x304b: publish_state_("load_current", raw / 100.0f); break;
            case 0x304e: publish_state_("pv_voltage", raw / 100.0f); break;
            case 0x304f: publish_state_("pv_current", raw / 100.0f); break;
            case 0x3045: publish_state_("battery_soc", raw); break;
            case 0x3037: publish_state_("controller_temperature", raw / 100.0f); break;
            case 0x3052: publish_state_("daily_production", raw / 100.0f); break;
            case 0x3053:
            case 0x3054: {
              static uint16_t total_hi = 0;
              if (reg_addr == 0x3054) total_hi = raw;
              else if (reg_addr == 0x3053) {
                uint32_t total = (total_hi << 16) | raw;
                publish_state_("total_production", total / 100.0f);
              }
              break;
            }
          }
        }

        // Расчёт мощностей
        auto it_bv = sensors_.find("battery_voltage");
        auto it_bc = sensors_.find("battery_current");
        auto it_bp = sensors_.find("battery_power");
        if (it_bv != sensors_.end() && it_bc != sensors_.end() && it_bp != sensors_.end()) {
          float v = it_bv->second->get_state();
          float c = it_bc->second->get_state();
          if (!std::isnan(v) && !std::isnan(c)) {
            it_bp->second->publish_state(v * c);
          }
        }

        auto it_pvv = sensors_.find("pv_voltage");
        auto it_pvc = sensors_.find("pv_current");
        auto it_pvp = sensors_.find("pv_power");
        if (it_pvv != sensors_.end() && it_pvc != sensors_.end() && it_pvp != sensors_.end()) {
          float v = it_pvv->second->get_state();
          float c = it_pvc->second->get_state();
          if (!std::isnan(v) && !std::isnan(c)) {
            it_pvp->second->publish_state(v * c);
          }
        }

        auto it_lv = sensors_.find("load_voltage");
        auto it_lc = sensors_.find("load_current");
        auto it_lp = sensors_.find("load_power");
        if (it_lv != sensors_.end() && it_lc != sensors_.end() && it_lp != sensors_.end()) {
          float v = it_lv->second->get_state();
          float c = it_lc->second->get_state();
          if (!std::isnan(v) && !std::isnan(c)) {
            it_lp->second->publish_state(v * c);
          }
        }

        // Расчёт КПД
        auto it_eff = sensors_.find("efficiency");
        if (it_eff != sensors_.end()) {
          auto it_pv = sensors_.find("pv_power");
          auto it_bat = sensors_.find("battery_power");
          if (it_pv != sensors_.end() && it_bat != sensors_.end()) {
            float pv = it_pv->second->get_state();
            float bat = it_bat->second->get_state();
            if (!std::isnan(pv) && pv > 0 && !std::isnan(bat) && bat >= 0) {
              it_eff->second->publish_state((bat / pv) * 100.0f);
            } else {
              it_eff->second->publish_state(NAN);
            }
          }
        }

        ESP_LOGD(TAG, "Data parsed successfully");
      } else {
        ESP_LOGW(TAG, "CRC mismatch");
      }

      this->buffer_.clear();
      this->expected_length_ = 0;
    }
  }

  if (this->expected_length_ > 0 && (now - this->last_fragment_time_) > 1000) {
    ESP_LOGW(TAG, "Fragment timeout");
    this->buffer_.clear();
    this->expected_length_ = 0;
  }
}

void SolarlifeComponent::register_sensor(sensor::Sensor *sensor, const std::string &type) {
  sensors_[type] = sensor;
}

void SolarlifeComponent::publish_state_(const std::string &type, float value) {
  auto it = sensors_.find(type);
  if (it != sensors_.end()) {
    it->second->publish_state(value);
  }
}

}  // namespace solarlife
}  // namespace esphome
