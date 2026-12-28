// Board support: StamPLC (Stamp-S3A / ESP32-S3FN8). Somente o necessário para a Missão 001.
// Pinagem confirmada em: https://docs.m5stack.com/en/core/StamPLC (PinMap PWR-CAN: G42 CAN_TX, G43 CAN_RX)
// e M5StamPLC/src/pin_config.h (STAMPLC_PIN_CAN_TX 42, STAMPLC_PIN_CAN_RX 43).
// ATENÇÃO: os exemplos do M5Unit-Roller usam GPIO 16/17 (outro hardware). Não servem para o StamPLC.
#pragma once
#include <stdint.h>

namespace board {

constexpr int kCanTx = 42;
constexpr int kCanRx = 43;

// Reservados para a interface local (Missão 002), ainda não usados:
//  - Display ST7789V2 135x240: MOSI 8, SCK 7, RS(DC) 6, CS 12, RST 3 (backlight via PI4IOE5V6408 P7)
//  - I2C interno (em uso: INA226 0x40, somente leitura): SDA 13, SCL 15
//  - Botões A/B/C e LED RGB: expansor PI4IOE5V6408 (I2C 0x43; SDA 13, SCL 15, INT 14)
//  - Buzzer: GPIO 44

void init();  // Serial USB (CDC) e barramento I2C interno. Não aciona nenhuma saída.

// Tensão de entrada do StamPLC (INA226 0x40, registrador de barramento 0x02, LSB 1,25 mV), em centivolts.
// Somente leitura. Essa tensão é repassada ao conector PWR-CAN e, portanto, alimenta o RollerCAN.
bool readSupplyCentiV(int32_t& out);

}  // namespace board
