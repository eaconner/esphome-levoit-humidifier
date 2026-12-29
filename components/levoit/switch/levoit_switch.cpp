#include "levoit_switch.h"
#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.switch";

void LevoitSwitch::setup() {
  ESP_LOGCONFIG(TAG, "Setting up Levoit Switch...");

  // Register state listener for power, display, RGB light, and auto off changes
  this->parent_->register_state_listener(
    static_cast<uint32_t>(LevoitState::POWER) |
    static_cast<uint32_t>(LevoitState::DISPLAY) |
    static_cast<uint32_t>(LevoitState::RGB_LIGHT_ON) |
    static_cast<uint32_t>(LevoitState::AUTO_OFF),
    [this](uint32_t currentBits) {
      this->update_state_();
    }
  );

  // Initial update
  this->update_state_();
}

void LevoitSwitch::turn_on() {
  ESP_LOGV(TAG, "Turning on %s switch",
    this->purpose_ == LevoitSwitchPurpose::MASTER_POWER ? "master power" :
    this->purpose_ == LevoitSwitchPurpose::DISPLAY_ON ? "display" :
    this->purpose_ == LevoitSwitchPurpose::RGB_LIGHT_ON ? "RGB light" :
    this->purpose_ == LevoitSwitchPurpose::AUTO_OFF ? "auto off" : "unknown");

  if (this->purpose_ == LevoitSwitchPurpose::MASTER_POWER) {
    this->parent_->set_request_state(
      static_cast<uint32_t>(LevoitState::POWER),
      0
    );
  } else if (this->purpose_ == LevoitSwitchPurpose::DISPLAY_ON) {
    this->parent_->set_request_state(
      static_cast<uint32_t>(LevoitState::DISPLAY),
      0
    );
  } else if (this->purpose_ == LevoitSwitchPurpose::RGB_LIGHT_ON) {
    this->parent_->set_request_state(
      static_cast<uint32_t>(LevoitState::RGB_LIGHT_ON),
      0
    );
  } else if (this->purpose_ == LevoitSwitchPurpose::AUTO_OFF) {
    this->parent_->set_request_state(
      static_cast<uint32_t>(LevoitState::AUTO_OFF),
      0
    );
  }
}

void LevoitSwitch::turn_off() {
  ESP_LOGV(TAG, "Turning off %s switch",
    this->purpose_ == LevoitSwitchPurpose::MASTER_POWER ? "master power" :
    this->purpose_ == LevoitSwitchPurpose::DISPLAY_ON ? "display" :
    this->purpose_ == LevoitSwitchPurpose::RGB_LIGHT_ON ? "RGB light" :
    this->purpose_ == LevoitSwitchPurpose::AUTO_OFF ? "auto off" : "unknown");

  if (this->purpose_ == LevoitSwitchPurpose::MASTER_POWER) {
    this->parent_->set_request_state(
      0,
      static_cast<uint32_t>(LevoitState::POWER)
    );
  } else if (this->purpose_ == LevoitSwitchPurpose::DISPLAY_ON) {
    this->parent_->set_request_state(
      0,
      static_cast<uint32_t>(LevoitState::DISPLAY)
    );
  } else if (this->purpose_ == LevoitSwitchPurpose::RGB_LIGHT_ON) {
    this->parent_->set_request_state(
      0,
      static_cast<uint32_t>(LevoitState::RGB_LIGHT_ON)
    );
  } else if (this->purpose_ == LevoitSwitchPurpose::AUTO_OFF) {
    this->parent_->set_request_state(
      0,
      static_cast<uint32_t>(LevoitState::AUTO_OFF)
    );
  }
}

void LevoitSwitch::dump_config() {
  ESP_LOGCONFIG(TAG, "Levoit Switch:");
  switch (this->purpose_) {
    case LevoitSwitchPurpose::MASTER_POWER:
      ESP_LOGCONFIG(TAG, "  Type: Master Power");
      break;
    case LevoitSwitchPurpose::DISPLAY_ON:
      ESP_LOGCONFIG(TAG, "  Type: Display");
      break;
    case LevoitSwitchPurpose::RGB_LIGHT_ON:
      ESP_LOGCONFIG(TAG, "  Type: RGB Light");
      break;
    case LevoitSwitchPurpose::AUTO_OFF:
      ESP_LOGCONFIG(TAG, "  Type: Auto Off");
      break;
  }
}

void LevoitSwitch::update_state_() {
  if (!this->parent_->is_ready()) {
    ESP_LOG_WARNING(this, "Levoit device is not ready yet");
    return;
  }

  // Get current state from parent
  uint32_t current_state = this->parent_->get_current_state();

  switch (this->purpose_) {
    case LevoitSwitchPurpose::MASTER_POWER:
      if (current_state & static_cast<uint32_t>(LevoitState::POWER)) {
        this->publish_state(true);
      } else {
        this->publish_state(false);
      }
      break;
    case LevoitSwitchPurpose::DISPLAY_ON:
      if (current_state & static_cast<uint32_t>(LevoitState::DISPLAY)) {
        this->publish_state(true);
      } else {
        this->publish_state(false);
      }
      break;
    case LevoitSwitchPurpose::RGB_LIGHT_ON:
      if (current_state & static_cast<uint32_t>(LevoitState::RGB_LIGHT_ON)) {
        this->publish_state(true);
      } else {
        this->publish_state(false);
      }
      break;
    case LevoitSwitchPurpose::AUTO_OFF:
      if (current_state & static_cast<uint32_t>(LevoitState::AUTO_OFF)) {
        this->publish_state(true);
      } else {
        this->publish_state(false);
      }
      break;
  }
}

}  // namespace levoit
}  // namespace esphome