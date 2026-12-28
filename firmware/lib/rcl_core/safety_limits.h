// Limites operacionais. Valores em centi (x100).
// Fundamentação (ver docs/decisions/0003-limites-iniciais.md):
//  - README do firmware interno: motor 3504 200KV, corrente de fase contínua máx. 0,5 A, 1 A curto prazo.
//  - Protocolo CAN: corrente aceita +-1200 mA; velocidade +-21.000.000 RPM (sem significado físico).
//  - Referência de exemplo oficial: 3000 RPM comandados resultam ~2340 RPM a 16 V.
#pragma once
#include <stdint.h>

namespace rcl {

struct Limits {
  int32_t speedMax;    // |RPM| x100
  int32_t currentMax;  // |mA| x100
  int32_t posMin;      // graus x100
  int32_t posMax;      // graus x100
};

// Padrão no boot: conservador, para os primeiros ensaios sem carga.
constexpr Limits kDefaultLimits = {300 * 100, 300 * 100, -3600 * 100, 3600 * 100};

// Teto compilado: o comando LIMIT não ultrapassa isto. Mudar exige recompilar.
constexpr Limits kCeilingLimits = {1500 * 100, 500 * 100, -36000 * 100, 36000 * 100};

// Faixa de alimentação do RollerCAN (documentada): 6-16 V. O StamPLC repassa a tensão de entrada.
constexpr int32_t kVinMinCenti = 6 * 100;
constexpr int32_t kVinMaxCenti = 16 * 100;

}  // namespace rcl
