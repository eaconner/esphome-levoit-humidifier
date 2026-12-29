#include "levoit_sensor.h"
#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.sensor";

void LevoitSensor::setup() {
  ESP_LOGCONFIG(TAG, "Setting up Levoit Sensor...");

  // Register state listener for humidity and temperature changes
  this->parent_->register_state_listener(
    static_cast<uint32_t>(LevoitState::CURRENT_HUMIDITY) |
    static_cast<uint32_t>(LevoitState::TARGET_HUMIDITY) |
    static_cast<uint32_t>(LevoitState::CURRENT_TEMPERATURE),
    [this](uint32_t currentBits) {
      this->update_state_();
    }
  );

  // Initial update
  this->update_state_();
}

void LevoitSensor::dump_config() {
  ESP_LOGCONFIG(TAG, "Levoit Sensor:");
  switch (this->purpose_) {
    case LevoitSensorPurpose::CURRENT_HUMIDITY:
      ESP_LOGCONFIG(TAG, "  Type: Current Humidity");
      break;
    case LevoitSensorPurpose::TARGET_HUMIDITY:
      ESP_LOGCONFIG(TAG, "  Type: Target Humidity");
      break;
    case LevoitSensorPurpose::TEMPERATURE:
      ESP_LOGCONFIG(TAG, "  Type: Temperature");
      break;
  }
  ESP_LOGCONFIG(TAG, "  Update interval: %d ms", this->update_interval_);
}

void LevoitSensor::update_state_() {
  if (!this->parent_->is_ready()) {
    ESP_LOG_WARNING(this, "Levoit device is not ready yet");
    return;
  }

  // Get current state from parent
  uint32_t current_state = this->parent_->get_current_state();

  switch (this->purpose_) {
    case LevoitSensorPurpose::CURRENT_HUMIDITY: {
      // Extract current humidity from state bits (byte 20)
      uint8_t humidity = (current_state >> 24) & 0xFF;
      ESP_LOGV(TAG, "Current humidity: %d%%", humidity);
      this->publish_state(humidity);
      break;
    }
    case LevoitSensorPurpose::TARGET_HUMIDITY: {
      // Extract target humidity from state bits (byte 19)
      uint8_t humidity = (current_state >> 16) & 0xFF;
      ESP_LOGV(TAG, "Target humidity: %d%%", humidity);
      this->publish_state(humidity);
      break;
    }
    case LevoitSensorPurpose::TEMPERATURE: {
      // Extract current temperature from state bits (byte 21)
      uint8_t temperature = (current_state >> 32) & 0xFF;
      ESP_LOGV(TAG, "Current temperature: %d°C", temperature);
      this->publish_state(temperature);
      break;
    }
  }
}

}  // namespace levoit
}  // namespace esphome