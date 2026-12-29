#pragma once

#include "esphome/core/component.h"
#include "esphome/components/levoit/levoit.h"
#include "esphome/components/switch/switch.h"

namespace esphome {
namespace levoit {

enum LevoitSwitchPurpose {
  MASTER_POWER,
  DISPLAY_ON,
  RGB_LIGHT_ON,
  AUTO_OFF,
};

class LevoitSwitch : public switch::Switch, public Component {
 public:
  LevoitSwitch(Levoit *parent, LevoitSwitchPurpose purpose) : parent_(parent), purpose_(purpose) {}
  void setup() override;
  void turn_on() override;
  void turn_off() override;
  void dump_config() override;

 protected:
  Levoit *parent_;
  LevoitSwitchPurpose purpose_;
};

}  // namespace levoit
}  // namespace esphome