// Board support: StamPLC (Stamp-S3A / ESP32-S3FN8).
// Pinagem CAN confirmada em https://docs.m5stack.com/en/core/StamPLC (G42 CAN_TX, G43 CAN_RX) e
// M5StamPLC/src/pin_config.h. Os exemplos do M5Unit-Roller usam GPIO 16/17 (outro hardware).
//
// Display ST7789V2 (135x240, usado em paisagem), botões A/B/C e backlight (expansor PI4IOE5V6408, I2C 0x43)
// e INA226 (0x40) são acessados pelo M5Unified/M5GFX, que detecta a placa. O barramento I2C interno
// (SDA 13, SCL 15) é usado SOMENTE pela tarefa da interface (ui_task.cpp); nenhuma outra tarefa o toca.
#pragma once
#include <stdint.h>

namespace board {

constexpr int kCanTx = 42;
constexpr int kCanRx = 43;

// Serial USB (CDC) e M5Unified (display, botões, INA226). Não aciona relés, buzzer nem nenhuma saída.
void init();

// Tensão de entrada do StamPLC (= PWR-CAN), em centivolts, do último valor lido pela tarefa da interface.
// Seguro para chamar de qualquer tarefa (valor em cache, sem I2C).
bool cachedSupplyCentiV(int32_t& out);
void storeSupplyCentiV(bool valid, int32_t centiV);

}  // namespace board
