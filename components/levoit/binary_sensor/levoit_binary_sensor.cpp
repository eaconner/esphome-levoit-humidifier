#include "levoit_binary_sensor.h"
#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.binary_sensor";

void LevoitBinarySensor::setup() {
  ESP_LOGCONFIG(TAG, "Setting up Levoit Binary Sensor...");

  // Register state listener for water tank and water level changes
  this->parent_->register_state_listener(
    static_cast<uint32_t>(LevoitState::TANK_INSTALLED) |
    static_cast<uint32_t>(LevoitState::WATER_LEVEL),
    [this](uint32_t currentBits) {
      this->update_state_();
    }
  );

  // Initial update
  this->update_state_();
}

void LevoitBinarySensor::dump_config() {
  ESP_LOGCONFIG(TAG, "Levoit Binary Sensor:");
  switch (this->purpose_) {
    case LevoitBinarySensorPurpose::WATER_TANK_INSTALLED:
      ESP_LOGCONFIG(TAG, "  Type: Water Tank Installed");
      break;
    case LevoitBinarySensorPurpose::WATER_LEVEL:
      ESP_LOGCONFIG(TAG, "  Type: Water Level");
      break;
  }
}

void LevoitBinarySensor::update_state_() {
  if (!this->parent_->is_ready()) {
    ESP_LOG_WARNING(this, "Levoit device is not ready yet");
    return;
  }

  // Get current state from parent
  uint32_t current_state = this->parent_->get_current_state();

  switch (this->purpose_) {
    case LevoitBinarySensorPurpose::WATER_TANK_INSTALLED: {
      // Extract water tank installed from state bits (byte 15)
      bool tank_installed = (current_state >> 8) & 0x01;
      ESP_LOGV(TAG, "Water tank installed: %s", tank_installed ? "yes" : "no");
      this->publish_state(tank_installed);
      break;
    }
    case LevoitBinarySensorPurpose::WATER_LEVEL: {
      // Extract water level from state bits (byte 18)
      // 0x00 = NOT EMPTY (good), 0x01 = EMPTY (bad)
      bool water_level_ok = (current_state >> 16) & 0x01;
      ESP_LOGV(TAG, "Water level: %s", water_level_ok ? "OK" : "EMPTY");
      this->publish_state(water_level_ok);
      break;
    }
  }
}

}  // namespace levoit
}  // namespace esphome