// Rastreador dos três botões: debounce, clique, repetição com aceleração e pressionamento longo.
// Puro (sem Arduino): recebe o estado bruto amostrado e o tempo, e devolve eventos.
#pragma once
#include <stdint.h>

namespace rcl {
namespace ui {

enum class Btn : uint8_t { A = 0, B = 1, C = 2 };

enum class EvType : uint8_t {
  Click,     // pressionado e solto antes do limiar de repetição/longo
  Repeat,    // mantido pressionado (A/C): disparos periódicos; level = 0, 1, 2 (aceleração)
  LongHold,  // B mantido >= kLongHoldMs: disparo único, ao atingir o limiar (DISABLE global)
  Chord,     // A e C pressionados juntos antes de qualquer repetição: disparo único (btn = A)
};

struct Event {
  Btn btn;
  EvType type;
  uint8_t level;  // só para Repeat
};

struct InputTiming {
  uint32_t debounceMs = 30;      // estado precisa ficar estável este tempo
  uint32_t repeatDelayMs = 450;  // início da repetição em A/C
  uint32_t repeatPeriodMs = 120;
  uint32_t accel1Ms = 1500;      // após este tempo pressionado: nível 1
  uint32_t accel2Ms = 3500;      // nível 2
  uint32_t longHoldMs = 800;     // B: DISABLE global
};

class ButtonTracker {
 public:
  explicit ButtonTracker(const InputTiming& t = InputTiming()) : t_(t) {}

  // raw: bit0 = A, bit1 = B, bit2 = C (1 = pressionado). Retorna o número de eventos escritos em out.
  int update(uint8_t raw, uint32_t nowMs, Event* out, int maxOut);

  bool pressed(Btn b) const { return st_[static_cast<int>(b)].stable; }

 private:
  struct State {
    bool stable = false;
    bool lastRaw = false;
    uint32_t rawSince = 0;
    uint32_t downSince = 0;
    uint32_t nextRepeat = 0;
    bool repeated = false;
    bool longFired = false;
  };
  InputTiming t_;
  State st_[3];
  bool chordFired_ = false;  // A+C já disparou; A e C ficam "consumidos" até ambos serem soltos
};

}  // namespace ui
}  // namespace rcl
