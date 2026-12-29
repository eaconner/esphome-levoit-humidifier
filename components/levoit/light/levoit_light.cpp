#include "levoit_light.h"
#include "esphome/core/log.h"

namespace esphome {
namespace levoit {

static const char *const TAG = "levoit.light";

void LevoitLight::setup() {
  ESP_LOGCONFIG(TAG, "Setting up Levoit Light...");
}

light::LightTraits LevoitLight::get_traits() {
  auto traits = light::LightTraits();
  traits.set_supported_color_modes({
    light::ColorMode::RGB,
  });
  return traits;
}

void LevoitLight::write_state(light::LightState *state) {
  float brightness;
  auto color = state->current_values_as_rgb(&brightness, state->is_rgbw());

  ESP_LOGV(TAG, "Setting light: r=%f, g=%f, b=%f, brightness=%f",
    color.get_red(), color.get_green(), color.get_blue(), brightness);

  // Convert brightness (0.0-1.0) to RGB values
  uint8_t r = (uint8_t)(color.get_red() * brightness * 255.0f);
  uint8_t g = (uint8_t)(color.get_green() * brightness * 255.0f);
  uint8_t b = (uint8_t)(color.get_blue() * brightness * 255.0f);

  // Send RGB light command
  // Payload format: {0x00, 0x01, r, g, b, 0x00, 0x00}
  // 0x00 = command prefix
  // 0x01 = light on
  // r, g, b = RGB values (0-255)
  // 0x00, 0x00 = unknown (possibly mode or reserved)

  this->parent_->send_rgb_light_command(r, g, b);
}

void LevoitLight::dump_config() {
  ESP_LOGCONFIG(TAG, "Levoit Light:");
  ESP_LOGCONFIG(TAG, "  Type: RGB Light");
}

}  // namespace levoit
}  // namespace esphome