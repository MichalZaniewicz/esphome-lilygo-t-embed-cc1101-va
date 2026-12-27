#pragma once
// T-Embed CC1101: what the board needs around sleep and for its fuel gauge.
// Sources: LilyGO's schematic V1.0 24-07-29 and examples/factory_test, TI's
// BQ27220 technical reference manual.

#include <driver/gpio.h>
#include <esp_rom_sys.h>

#include "esphome/components/i2c/i2c.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace board {

static const char *const TAG = "board";

// --- sleep ---------------------------------------------------------------------
// Power switch of the LEDs, the speaker, infrared and the radio; backlight; reset
// of the NFC chip. All three have to stay low, a floating pin may switch them on.
static const gpio_num_t LOW_IN_SLEEP[] = {GPIO_NUM_15, GPIO_NUM_21, GPIO_NUM_45};

inline void output(gpio_num_t pin, int level) {
  gpio_reset_pin(pin);
  gpio_set_level(pin, level);
  gpio_set_direction(pin, GPIO_MODE_OUTPUT);
}

// The screen has no power switch, so it gets the "sleep in" command. The SPI
// driver is not used after this, hence the pins are moved by hand.
inline void screen_sleep() {
  const gpio_num_t CLK = GPIO_NUM_11, MOSI = GPIO_NUM_9, CS = GPIO_NUM_41, DC = GPIO_NUM_16;
  output(CS, 1);
  output(CLK, 0);
  output(MOSI, 0);
  output(DC, 0);
  gpio_set_level(CS, 0);
  for (int bit = 7; bit >= 0; bit--) {
    gpio_set_level(MOSI, (0x10 >> bit) & 1);
    esp_rom_delay_us(1);
    gpio_set_level(CLK, 1);
    esp_rom_delay_us(1);
    gpio_set_level(CLK, 0);
  }
  gpio_set_level(CS, 1);
  gpio_hold_en(CS);
  esphome::delay(6);
}

inline void power_down() {
  screen_sleep();
  for (gpio_num_t pin : LOW_IN_SLEEP) {
    output(pin, 0);
    gpio_hold_en(pin);
  }
  gpio_deep_sleep_hold_en();
}

inline void power_up() {  // first thing after a start
  gpio_deep_sleep_hold_dis();
  for (gpio_num_t pin : LOW_IN_SLEEP)
    gpio_hold_dis(pin);
  gpio_hold_dis(GPIO_NUM_41);
}

// --- fuel gauge ------------------------------------------------------------------
// The BQ27220 keeps its settings in RAM. Once the battery has been flat it is back
// at 3000 mAh and the percentage is wrong, so the settings are written again.
class FuelGauge {
 public:
  FuelGauge(esphome::i2c::I2CDevice *gauge, esphome::i2c::I2CDevice *charger) : gauge_(gauge), charger_(charger) {}

  void setup(uint16_t capacity) {
    const int now = this->word_(0x3C);
    if (now < 0 || now == capacity)
      return;
    ESP_LOGI(TAG, "Fuel gauge set to %d mAh, writing %u mAh", now, capacity);
    // The first estimate comes from the voltage, which charging would raise. The
    // charger is switched on again below, and by the interval in core.yaml.
    this->charging_(false);
    this->wait_(1500);
    const bool ok = this->write_all_(capacity);
    this->charging_(true);
    ESP_LOGI(TAG, "Fuel gauge: %s, %d mAh, %d%%", ok ? "OK" : "FAILED", this->word_(0x3C), this->word_(0x2C));
  }

 protected:
  struct Setting {
    uint16_t address, value;
    uint8_t size;
  };

  static void wait_(uint32_t ms) {
    for (; ms > 0; ms -= std::min<uint32_t>(ms, 50)) {
      esphome::App.feed_wdt();
      esphome::delay(std::min<uint32_t>(ms, 50));
    }
  }
  int word_(uint8_t reg) {
    uint8_t d[2];
    return this->gauge_->read_register(reg, d, 2) == esphome::i2c::ERROR_OK ? d[0] | d[1] << 8 : -1;
  }
  void control_(uint16_t command, uint8_t reg = 0x00) {
    const uint8_t d[2] = {(uint8_t) command, (uint8_t) (command >> 8)};
    this->gauge_->write_register(reg, d, 2);
    wait_(10);
  }
  void charging_(bool on) {
    uint8_t v;
    if (this->charger_->read_register(0x03, &v, 1) != esphome::i2c::ERROR_OK)
      return;
    v = on ? v | 0x10 : v & ~0x10;
    this->charger_->write_register(0x03, &v, 1);
  }
  // Waits until the bits of OperationStatus() read as wanted.
  bool status_(uint16_t mask, uint16_t want) {
    for (int i = 0; i < 100; i++) {
      const int v = this->word_(0x3A);
      if (v >= 0 && (v & mask) == want)
        return true;
      wait_(20);
    }
    return false;
  }
  void write_(const Setting &s) {
    uint8_t d[4] = {(uint8_t) s.address, (uint8_t) (s.address >> 8)};
    if (s.size == 2) {
      d[2] = s.value >> 8;
      d[3] = s.value;
    } else {
      d[2] = s.value;
    }
    uint8_t sum = 0;
    for (int i = 0; i < 2 + s.size; i++)
      sum += d[i];
    this->gauge_->write_register(0x3E, d, 2 + s.size);
    esphome::delay(1);
    const uint8_t end[2] = {(uint8_t) (0xFF - sum), (uint8_t) (4 + s.size)};
    this->gauge_->write_register(0x60, end, 2);
    wait_(10);
  }
  bool write_all_(uint16_t capacity) {
    static constexpr uint16_t SECURITY = 0x0006, UNSEALED = 0x0004, UPDATING = 0x0400;
    this->control_(0x0414);  // unseal
    this->control_(0x3672);
    if (!this->status_(SECURITY, UNSEALED))
      return false;
    this->control_(0x0090, 0x3E);
    bool ok = this->status_(UPDATING, UPDATING);
    if (ok) {
      const Setting settings[] = {
          {0x929B, 0x0D31, 2},    // how it counts
          {0x9206, 0x0C8C, 2},    // operation configuration A
          {0x9208, 0x4C, 1},      // operation configuration B
          {0x929D, capacity, 2},  // full charge
          {0x929F, capacity, 2},  // design
          // Voltage at 0, 10, ... 100% discharged
          {0x92BD, 4183, 2}, {0x92BF, 4043, 2}, {0x92C1, 3925, 2}, {0x92C3, 3821, 2},
          {0x92C5, 3725, 2}, {0x92C7, 3665, 2}, {0x92C9, 3619, 2}, {0x92CB, 3585, 2},
          {0x92CD, 3515, 2}, {0x92CF, 3439, 2}, {0x92D1, 3299, 2},
          // Voltage at the end of the battery
          {0x92B4, 3300, 2}, {0x92B7, 3321, 2}, {0x92BA, 3355, 2},
          {0x91DE, 1, 1},  // smallest current it counts, mA
          {0x9217, 1, 2},  // below this it measures less often, mA
      };
      for (const auto &s : settings)
        this->write_(s);
    }
    this->control_(0x0091);  // leave and start over
    wait_(2000);
    ok &= this->status_(UPDATING, 0);
    this->control_(0x0030);  // seal
    return ok && this->word_(0x3C) == capacity;
  }

  esphome::i2c::I2CDevice *gauge_, *charger_;
};

}  // namespace board
