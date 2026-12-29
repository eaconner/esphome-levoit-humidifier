#include "levoit_sensor.h"
#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.sensor";

void LevoitSensor::setup() {
  ESP_LOGCONFIG(TAG, "Setting up Levoit Sensor...");

  // Register state listener for humidity and temperature changes
  uint32_t mask = 0;
  switch (this->purpose_) {
    case LevoitSensorPurpose::CURRENT_HUMIDITY:
      mask = static_cast<uint32_t>(LevoitState::CURRENT_HUMIDITY_CHANGE);
      break;
    case LevoitSensorPurpose::TARGET_HUMIDITY:
      mask = static_cast<uint32_t>(LevoitState::TARGET_HUMIDITY_CHANGE);
      break;
    case LevoitSensorPurpose::TEMPERATURE:
      mask = static_cast<uint32_t>(LevoitState::TEMPERATURE_CHANGE);
      break;
  }

  this->parent_->register_state_listener(
    mask,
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
}

void LevoitSensor::update_state_() {
  if (!this->parent_->is_ready()) {
    ESP_LOGW(TAG, "Levoit device is not ready yet");
    return;
  }

  // Read the value from the parent and clear the change flag
  uint32_t mask = 0;
  switch (this->purpose_) {
    case LevoitSensorPurpose::CURRENT_HUMIDITY: {
      uint8_t humidity = this->parent_->current_humidity;
      ESP_LOGV(TAG, "Current humidity: %d%%", humidity);
      this->publish_state(humidity);
      // Clear the change flag
      this->parent_->set_request_state(0, static_cast<uint32_t>(LevoitState::CURRENT_HUMIDITY_CHANGE), false);
      break;
    }
    case LevoitSensorPurpose::TARGET_HUMIDITY: {
      uint8_t humidity = this->parent_->target_humidity;
      ESP_LOGV(TAG, "Target humidity: %d%%", humidity);
      this->publish_state(humidity);
      // Clear the change flag
      this->parent_->set_request_state(0, static_cast<uint32_t>(LevoitState::TARGET_HUMIDITY_CHANGE), false);
      break;
    }
    case LevoitSensorPurpose::TEMPERATURE: {
      uint8_t temperature = this->parent_->temperature;
      ESP_LOGV(TAG, "Current temperature: %d°C", temperature);
      this->publish_state(temperature);
      // Clear the change flag
      this->parent_->set_request_state(0, static_cast<uint32_t>(LevoitState::TEMPERATURE_CHANGE), false);
      break;
    }
  }
}

}  // namespace levoit
}  // namespace esphome