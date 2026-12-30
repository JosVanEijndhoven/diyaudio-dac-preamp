#pragma once

#include <cmath>
#include <cstdint>
#include <string>

#include "esphome/core/component.h"
#include "esphome/core/log.h"

namespace diy_dac {

constexpr uint8_t FPGA_POWER_INPUT_REG = 0x30;
constexpr uint8_t FPGA_RELAY_REG = 0x31;
constexpr uint8_t FPGA_STATUS_REG = 0x34;
constexpr uint8_t FPGA_POWER_STATUS_REG = 0x35;

constexpr uint8_t ANALOG_ATTENUATION_THRESHOLD = 44;

inline uint8_t fpga_power_input_value(uint8_t channel) {
  return channel <= 3
      ? static_cast<uint8_t>(0x80 | (channel << 2))
      : static_cast<uint8_t>(0x80 | 0x01);
}

inline bool use_relay_attenuation(uint8_t volume) {
  return volume <= ANALOG_ATTENUATION_THRESHOLD;
}

inline void set_volume_mute(bool mute_override) {
  if (id(only_update_ui))
    return;

  uint8_t vol = std::lround(id(volume).state);
  bool mutes = id(mute).state || mute_override;
  if (mutes)
    vol = 0;

  const uint8_t attenuate = use_relay_attenuation(vol);
  if (attenuate && vol != 0)
    vol += 20;  // compensate on-chip attenuation for relay use

  int err = id(i2c_receiver).write_register(FPGA_RELAY_REG, &attenuate, 1);
  if (err) {
    const std::string msg = "set volume: i2c-fpga error " + std::to_string(err);
    ESP_LOGE("i2c", msg.c_str());
    id(dac_status).publish_state(msg.c_str());
  }

  if (id(power_is_on)) {
    // The DAC chips are inaccessible while analog power is off.
    id(i2c_dac_l).set_volume64(vol);
    id(i2c_dac_r).set_volume64(vol);
  }
}

}  // namespace diy_dac
