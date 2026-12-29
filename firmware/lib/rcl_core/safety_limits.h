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
// Posição (revisão de 2026-12-29, Missão 002A): o teto NÃO restringe a coordenada absoluta acumulada do motor
// (que pode passar de 387.000 graus após muitas voltas nos modos SPEED/CURRENT). Os extremos da janela só
// precisam ser representáveis pelo protocolo (+-21.000.000 graus = +-kCentiMax centigraus); a restrição de
// segurança passa a ser a LARGURA da janela (kMaxWindowWidth), igual à amplitude antes permitida (-36000..36000).
// Largura da janela != deslocamento máximo de um comando (ver docs/decisions/0003-limites-iniciais.md).
constexpr Limits kCeilingLimits = {1500 * 100, 500 * 100, -2100000000, 2100000000};
constexpr int64_t kMaxWindowWidth = 72000LL * 100;  // centigraus

// Faixa de alimentação do RollerCAN (documentada): 6-16 V. O StamPLC repassa a tensão de entrada.
constexpr int32_t kVinMinCenti = 6 * 100;
constexpr int32_t kVinMaxCenti = 16 * 100;

}  // namespace rcl
