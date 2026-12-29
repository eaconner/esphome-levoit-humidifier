#pragma once

#include "esphome/core/component.h"
#include "esphome/components/levoit/levoit.h"
#include "esphome/components/switch/switch.h"

namespace esphome {
namespace levoit {

enum LevoitSwitchPurpose : uint8_t { MASTER_POWER, DISPLAY_ON, RGB_LIGHT_ON, AUTO_OFF };

class LevoitSwitch : public switch_::Switch, public Component {
 public:
  LevoitSwitch(Levoit *parent, LevoitSwitchPurpose purpose) : parent_(parent), purpose_(purpose) {}
  void setup() override;
  void dump_config() override;

 protected:
  void write_state(bool state) override;
  void update_state_();
  uint32_t get_mask_(LevoitSwitchPurpose purpose);

  Levoit *parent_;
  LevoitSwitchPurpose purpose_;
};

}  // namespace levoit
}  // namespace esphome