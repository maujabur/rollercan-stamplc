#include "board.h"

#include <Arduino.h>
#include <M5Unified.h>

#include "console.h"

namespace board {

namespace {
portMUX_TYPE gMux = portMUX_INITIALIZER_UNLOCKED;
bool gSupplyValid = false;
int32_t gSupply = 0;
}  // namespace

void init() {
  console::begin();  // USB Serial/JTAG (HWCDC do Arduino-ESP32), ver console.cpp

  auto cfg = M5.config();
  cfg.serial_baudrate = 0;   // a Serial (HWCDC) é iniciada por console::begin()
  cfg.internal_spk = false;  // buzzer (GPIO 44) desligado
  cfg.internal_mic = false;
  cfg.internal_imu = false;
  cfg.external_imu = false;
  cfg.external_rtc = false;
  cfg.clear_display = true;
  M5.begin(cfg);
}

bool cachedSupplyCentiV(int32_t& out) {
  portENTER_CRITICAL(&gMux);
  bool v = gSupplyValid;
  out = gSupply;
  portEXIT_CRITICAL(&gMux);
  return v;
}

void storeSupplyCentiV(bool valid, int32_t centiV) {
  portENTER_CRITICAL(&gMux);
  gSupplyValid = valid;
  gSupply = centiV;
  portEXIT_CRITICAL(&gMux);
}

}  // namespace board
