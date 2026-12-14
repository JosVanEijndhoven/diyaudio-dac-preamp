#include "pcm1792_i2c.h"
#include "esphome/core/log.h"
#include "esphome/core/hal.h"
#include <cinttypes>
 
namespace esphome {
namespace pcm1792_i2c {
 
static const char *const TAG = "pcm1792";
 
void Pcm1792I2C::dump_config() {
  ESP_LOGCONFIG(TAG, "Pcm1792");
  LOG_I2C_DEVICE(this);
  ESP_LOGCONFIG(TAG, "  Mode: 0x%08x {%s}", (unsigned int)(mode_), mode_to_string().c_str());
}

void Pcm1792I2C::setup() {
  if (this->has_mode_) {
    if (this->apply_mode_(this->mode_) != i2c::ERROR_OK) {
      ESP_LOGE(TAG, "Failed to initialize PCM1792 over I2C");
      this->mark_failed();
    }
  }
}

i2c::ErrorCode Pcm1792I2C::set_mode(uint32_t mode) {
  this->mode_ = mode;
  this->has_mode_ = true;
  // Only write over I2C if setup() has already run
  if (!this->is_ready()) {
    return i2c::ERROR_OK;
  }
  return this->apply_mode_(mode);
}

i2c::ErrorCode Pcm1792I2C::apply_mode_(uint32_t mode) {
  ESP_LOGI(TAG, "Init PCM1792 mode=0x%08x on i2c bus_addr=0x%02x", (unsigned int) mode, this->address_);
  std::array<uint8_t, 4> dacmode = {0, 0, 0, 0};
  for (int i = 0; i < 4; i++, mode >>= 8) {
    dacmode[i] = mode & 0xff;
  }
  return this->write_register(REG_MODE, dacmode.data(), dacmode.size());
}

ErrorCode Pcm1792I2C::set_volume64(uint8_t volume) {
  volume = std::min(volume, (uint8_t)64u);  // protect against out-of-bound argument
  const uint8_t vol_dac = (volume == 0) ? 0 : 2 * volume + 127; // pcm1792 uses 0..255
  const std::array<uint8_t, 2> i2c_data = {vol_dac, vol_dac};
  ESP_LOGI(TAG, "Set PCM1792 volume=%02d on i2c bus_addr=0x%02x", volume, address_);
  return write_register(REG_VOLUME, i2c_data.data(), i2c_data.size());
}

ErrorCode Pcm1792I2C::get_volume64(uint8_t *volume) {
  std::array<uint8_t, 2> i2c_data = {0,0};  // for left and right channel
  ErrorCode err = read_register(REG_VOLUME, i2c_data.data(), i2c_data.size());
  uint16_t vol_sum = (uint16_t)(i2c_data[0]) + (uint16_t)(i2c_data[1]);
  uint8_t vol_scaled = (vol_sum + 2) / 4; // round 1/4db steps to 1db, max scaled value is 128 
  uint8_t vol64 = (vol_scaled >= 64) ? (vol_scaled - 64) : 0;
  if (volume) *volume = vol64;
  return err;
}

std::string Pcm1792I2C::mode_to_string() const {
  uint32_t mode = mode_;
  std::string names;
  std::string sep = "";
  if (!has_mode_) {
    return "not set";
  }

  // for multi-bit fields
  for (const auto& field: mode_names_field_zero) {
    uint32_t field_mask = field.first;
    if (mode & field_mask) {
      auto it = mode_names.find(mode & field_mask);
      if (it != mode_names.end()) {
        names += sep + it->second;
      }
      mode &= ~field_mask;  // remove processed non-zero field
    } else {
      names += sep + field.second;
    }
    sep = ",";
  }
  // for single-bit fields
  for (const auto& field: mode_names) {
    uint32_t field_mask = field.first;  // presumably has a only single bit raised
    if (mode & field_mask) {
      names += sep + field.second;
    }
  }
  return names;
}

}  // namespace pcm1792_i2c
}  // namespace esphome
