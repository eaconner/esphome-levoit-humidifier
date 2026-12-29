#pragma once

#include "esphome/core/component.h"
#include "esphome/components/levoit/levoit.h"
#include "esphome/components/light/light_output.h"

namespace esphome {
namespace levoit {

class LevoitLight : public Component, public light::LightOutput {
 public:
  LevoitLight(Levoit *parent) : parent_(parent) {}
  void setup() override;
  light::LightTraits get_traits() override;
  void write_state(light::LightState *state) override;
  void dump_config() override;

 protected:
  Levoit *parent_;
};

}  // namespace levoit
}  // namespace esphome