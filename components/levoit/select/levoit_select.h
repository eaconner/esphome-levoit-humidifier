#pragma once

#include "esphome/core/component.h"
#include "esphome/components/levoit/levoit.h"
#include "esphome/components/select/select.h"

namespace esphome {
namespace levoit {

enum class LevoitSelectPurpose {
  MIST_LEVEL,
  WARM_LEVEL,
};

class LevoitSelect : public Component, public select::Select {
 public:
  LevoitSelect(Levoit *parent, LevoitSelectPurpose purpose) : parent_(parent), purpose_(purpose) {}
  void setup() override;
  void control(const std::string &value) override;
  void dump_config() override;

 protected:
  void update_state_();

  Levoit *parent_;
  LevoitSelectPurpose purpose_;
};

}  // namespace levoit
}  // namespace esphome