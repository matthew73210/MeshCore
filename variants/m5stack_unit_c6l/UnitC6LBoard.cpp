#include <Arduino.h>
#include "target.h"

UnitC6LBoard board;

#if defined(P_LORA_SCLK)
  static SPIClass spi(0);
  RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY, spi);
#else
  RADIO_CLASS radio = new Module(P_LORA_NSS, P_LORA_DIO_1, P_LORA_RESET, P_LORA_BUSY);
#endif

WRAPPER_CLASS radio_driver(radio, board);

ESP32RTCClock fallback_clock;
AutoDiscoverRTCClock rtc_clock(fallback_clock);
SensorManager sensors;

namespace {
constexpr uint8_t IOE_ADDR = 0x43;
constexpr uint8_t IOE_REG_DIRECTION = 0x03;
constexpr uint8_t IOE_REG_OUTPUT = 0x05;
constexpr uint8_t IOE_REG_HIGH_Z = 0x07;
constexpr uint8_t IOE_SX_LNA_EN = 5;
constexpr uint8_t IOE_SX_ANT_SW = 6;
constexpr uint8_t IOE_SX_NRST = 7;
constexpr uint8_t IOE_LORA_MASK = (1 << IOE_SX_LNA_EN) | (1 << IOE_SX_ANT_SW) | (1 << IOE_SX_NRST);

bool ioe_write_reg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(IOE_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool ioe_read_reg(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(IOE_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(IOE_ADDR, static_cast<uint8_t>(1)) != 1) {
    return false;
  }
  value = Wire.read();
  return true;
}

bool ioe_update_reg(uint8_t reg, uint8_t mask, uint8_t value) {
  uint8_t current = 0;
  return ioe_read_reg(reg, current) && ioe_write_reg(reg, (current & ~mask) | (value & mask));
}
}

bool UnitC6LBoard::initIOExpander() {
  if (!ioe_update_reg(IOE_REG_OUTPUT, IOE_LORA_MASK, (1 << IOE_SX_LNA_EN) | (1 << IOE_SX_ANT_SW))) {
    return false;
  }
  if (!ioe_update_reg(IOE_REG_DIRECTION, IOE_LORA_MASK, IOE_LORA_MASK)) {
    return false;
  }
  if (!ioe_update_reg(IOE_REG_HIGH_Z, IOE_LORA_MASK, 0)) {
    return false;
  }

  delay(100);
  return ioe_update_reg(IOE_REG_OUTPUT, (1 << IOE_SX_NRST), (1 << IOE_SX_NRST));
}

bool radio_init() {
  fallback_clock.begin();
  rtc_clock.begin(Wire);

  if (!board.initIOExpander()) {
    return false;
  }

#if defined(P_LORA_SCLK)
  spi.begin(P_LORA_SCLK, P_LORA_MISO, P_LORA_MOSI);
  return radio.std_init(&spi);
#else
  return radio.std_init();
#endif
}

uint32_t radio_get_rng_seed() {
  return radio.random(0x7FFFFFFF);
}

void radio_set_params(float freq, float bw, uint8_t sf, uint8_t cr) {
  radio.setFrequency(freq);
  radio.setSpreadingFactor(sf);
  radio.setBandwidth(bw);
  radio.setCodingRate(cr);
}

void radio_set_tx_power(uint8_t dbm) {
  radio.setOutputPower(dbm);
}

mesh::LocalIdentity radio_new_identity() {
  RadioNoiseListener rng(radio);
  return mesh::LocalIdentity(&rng);  // create new random identity
}
