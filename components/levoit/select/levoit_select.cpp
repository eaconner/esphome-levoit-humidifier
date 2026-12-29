#include "levoit_select.h"
#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.select";

void LevoitSelect::setup() {
  ESP_LOGCONFIG(TAG, "Setting up Levoit Select...");

  // Register state listener for mist level and warm level changes
  this->parent_->register_state_listener(
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_1) |
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_2) |
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_3) |
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_4) |
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_5) |
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_6) |
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_7) |
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_8) |
    static_cast<uint32_t>(LevoitState::MIST_LEVEL_9) |
    static_cast<uint32_t>(LevoitState::WARM_LEVEL_0) |
    static_cast<uint32_t>(LevoitState::WARM_LEVEL_1) |
    static_cast<uint32_t>(LevoitState::WARM_LEVEL_2) |
    static_cast<uint32_t>(LevoitState::WARM_LEVEL_3),
    [this](uint32_t currentBits) {
      this->update_state_();
    }
  );

  // Initial update
  this->update_state_();
}

void LevoitSelect::control(const std::string &value) {
  ESP_LOGV(TAG, "Setting %s level: %s",
    this->purpose_ == LevoitSelectPurpose::MIST_LEVEL ? "mist" : "warm",
    value.c_str());

  if (this->purpose_ == LevoitSelectPurpose::MIST_LEVEL) {
    // Parse mist level (1-9)
    int level = 0;
    // Simple string to int conversion without exceptions
    if (value.length() == 1 && value[0] >= '1' && value[0] <= '9') {
      level = value[0] - '0';
    } else {
      ESP_LOGW(TAG, "Invalid mist level: %s", value.c_str());
      return;
    }

    if (level < 1 || level > 9) {
      ESP_LOGW(TAG, "Mist level must be between 1 and 9");
      return;
    }

    // Set the state bits for the requested mist level
    uint32_t on_mask = 0;
    switch (level) {
      case 1: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_1); break;
      case 2: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_2); break;
      case 3: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_3); break;
      case 4: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_4); break;
      case 5: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_5); break;
      case 6: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_6); break;
      case 7: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_7); break;
      case 8: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_8); break;
      case 9: on_mask = static_cast<uint32_t>(LevoitState::MIST_LEVEL_9); break;
    }

    // Clear all other mist level bits
    uint32_t off_mask =
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_1) |
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_2) |
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_3) |
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_4) |
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_5) |
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_6) |
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_7) |
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_8) |
      static_cast<uint32_t>(LevoitState::MIST_LEVEL_9);
    off_mask &= ~on_mask;

    this->parent_->set_request_state(on_mask, off_mask);

  } else if (this->purpose_ == LevoitSelectPurpose::WARM_LEVEL) {
    // Parse warm level (0-3)
    int level = 0;
    // Simple string to int conversion without exceptions
    if (value.length() == 1 && value[0] >= '0' && value[0] <= '3') {
      level = value[0] - '0';
    } else {
      ESP_LOGW(TAG, "Invalid warm level: %s", value.c_str());
      return;
    }

    if (level < 0 || level > 3) {
      ESP_LOGW(TAG, "Warm level must be between 0 and 3");
      return;
    }

    // Set the state bits for the requested warm level
    uint32_t on_mask = 0;
    switch (level) {
      case 0: on_mask = static_cast<uint32_t>(LevoitState::WARM_LEVEL_0); break;
      case 1: on_mask = static_cast<uint32_t>(LevoitState::WARM_LEVEL_1); break;
      case 2: on_mask = static_cast<uint32_t>(LevoitState::WARM_LEVEL_2); break;
      case 3: on_mask = static_cast<uint32_t>(LevoitState::WARM_LEVEL_3); break;
    }

    // Clear all other warm level bits
    uint32_t off_mask =
      static_cast<uint32_t>(LevoitState::WARM_LEVEL_0) |
      static_cast<uint32_t>(LevoitState::WARM_LEVEL_1) |
      static_cast<uint32_t>(LevoitState::WARM_LEVEL_2) |
      static_cast<uint32_t>(LevoitState::WARM_LEVEL_3);
    off_mask &= ~on_mask;

    this->parent_->set_request_state(on_mask, off_mask);
  }
}

void LevoitSelect::dump_config() {
  ESP_LOGCONFIG(TAG, "Levoit Select:");
  switch (this->purpose_) {
    case LevoitSelectPurpose::MIST_LEVEL:
      ESP_LOGCONFIG(TAG, "  Type: Mist Level");
      ESP_LOGCONFIG(TAG, "  Options: 1-9");
      break;
    case LevoitSelectPurpose::WARM_LEVEL:
      ESP_LOGCONFIG(TAG, "  Type: Warm Level");
      ESP_LOGCONFIG(TAG, "  Options: 0-3");
      break;
  }
}

void LevoitSelect::update_state_() {
  if (!this->parent_->is_ready()) {
    ESP_LOGW(TAG, "Levoit device is not ready yet");
    return;
  }

  // Get current state from parent
  uint32_t current_state = this->parent_->get_current_state();

  if (this->purpose_ == LevoitSelectPurpose::MIST_LEVEL) {
    // Determine which mist level is active
    int level = 0;
    if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_1)) level = 1;
    else if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_2)) level = 2;
    else if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_3)) level = 3;
    else if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_4)) level = 4;
    else if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_5)) level = 5;
    else if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_6)) level = 6;
    else if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_7)) level = 7;
    else if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_8)) level = 8;
    else if (current_state & static_cast<uint32_t>(LevoitState::MIST_LEVEL_9)) level = 9;

    this->publish_state(std::to_string(level));

  } else if (this->purpose_ == LevoitSelectPurpose::WARM_LEVEL) {
    // Determine which warm level is active
    int level = 0;
    if (current_state & static_cast<uint32_t>(LevoitState::WARM_LEVEL_0)) level = 0;
    else if (current_state & static_cast<uint32_t>(LevoitState::WARM_LEVEL_1)) level = 1;
    else if (current_state & static_cast<uint32_t>(LevoitState::WARM_LEVEL_2)) level = 2;
    else if (current_state & static_cast<uint32_t>(LevoitState::WARM_LEVEL_3)) level = 3;

    this->publish_state(std::to_string(level));
  }
}

}  // namespace levoit
}  // namespace esphome