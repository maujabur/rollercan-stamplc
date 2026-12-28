#include "board.h"

#include <Arduino.h>
#include <Wire.h>

namespace board {

namespace {
constexpr int kI2cSda = 13;
constexpr int kI2cScl = 15;
constexpr uint8_t kIna226Addr = 0x40;
}  // namespace

void init() {
  Serial.setTxBufferSize(4096);  // antes de begin(): absorve rajadas como HELP
  Serial.begin(115200);       // ignorado em USB CDC nativo; mantido por clareza
  // Sem terminal conectado o HWCDC descarta sem bloquear. Com terminal conectado, o timeout permite
  // entregar rajadas (HELP); com timeout 0 bytes eram perdidos. 50 ms limita o atraso se o terminal pausar.
  Serial.setTxTimeoutMs(50);
  Wire.begin(kI2cSda, kI2cScl, 100000);
  Wire.setTimeOut(20);
}

bool readSupplyCentiV(int32_t& out) {
  Wire.beginTransmission(kIna226Addr);
  Wire.write(0x02);  // Bus Voltage Register
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(static_cast<int>(kIna226Addr), 2) != 2) return false;
  uint16_t raw = static_cast<uint16_t>(Wire.read() << 8);
  raw |= static_cast<uint16_t>(Wire.read());
  out = static_cast<int32_t>((static_cast<uint32_t>(raw) * 125 + 500) / 1000);  // 1,25 mV/LSB -> centivolts
  return true;
}

}  // namespace board
