#pragma once

#include "esphome/core/component.h"
#include "esphome/components/levoit/levoit.h"
#include "esphome/components/binary_sensor/binary_sensor.h"

namespace esphome {
namespace levoit {

enum LevoitBinarySensorPurpose {
  WATER_TANK_INSTALLED,
  WATER_LEVEL,
};

class LevoitBinarySensor : public Component, public binary_sensor::BinarySensor {
 public:
  LevoitBinarySensor(Levoit *parent, LevoitBinarySensorPurpose purpose) : parent_(parent), purpose_(purpose) {}
  void setup() override;
  void dump_config() override;

 protected:
  void update_state_();

  Levoit *parent_;
  LevoitBinarySensorPurpose purpose_;
};

}  // namespace levoit
}  // namespace esphome