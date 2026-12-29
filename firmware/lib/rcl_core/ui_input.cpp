#include "ui_input.h"

namespace rcl {
namespace ui {

int ButtonTracker::update(uint8_t raw, uint32_t now, Event* out, int maxOut) {
  int n = 0;
  auto emit = [&](Btn b, EvType ty, uint8_t level) {
    if (n < maxOut) out[n++] = Event{b, ty, level};
  };
  for (int i = 0; i < 3; ++i) {
    State& s = st_[i];
    const Btn b = static_cast<Btn>(i);
    const bool r = (raw >> i) & 1;
    if (r != s.lastRaw) {
      s.lastRaw = r;
      s.rawSince = now;
    }
    // debounce: só aceita a transição após estabilidade
    if (r != s.stable && (now - s.rawSince) >= t_.debounceMs) {
      s.stable = r;
      if (r) {
        s.downSince = now;
        s.nextRepeat = now + t_.repeatDelayMs;
        s.repeated = false;
        s.longFired = false;
      } else {
        if (!s.repeated && !s.longFired) emit(b, EvType::Click, 0);
      }
    }
    if (!s.stable) continue;
    if (chordFired_ && b != Btn::B) continue;  // A/C consumidos pelo acorde: sem repetição
    const uint32_t held = now - s.downSince;
    if (b == Btn::B) {
      if (!s.longFired && held >= t_.longHoldMs) {
        s.longFired = true;
        emit(b, EvType::LongHold, 0);
      }
    } else if (now >= s.nextRepeat) {
      uint8_t level = held >= t_.accel2Ms ? 2 : (held >= t_.accel1Ms ? 1 : 0);
      s.repeated = true;
      s.nextRepeat = now + t_.repeatPeriodMs;
      emit(b, EvType::Repeat, level);
    }
  }
  // Acorde A+C: ambos pressionados e nenhum começou a repetir. Marca os dois como consumidos (sem clique
  // ao soltar). Liberado quando A e C estiverem soltos.
  State& a = st_[static_cast<int>(Btn::A)];
  State& c = st_[static_cast<int>(Btn::C)];
  if (!chordFired_ && a.stable && c.stable && !a.repeated && !c.repeated) {
    chordFired_ = true;
    a.repeated = c.repeated = true;  // suprime o Click na soltura
    emit(Btn::A, EvType::Chord, 0);
  }
  if (chordFired_ && !a.stable && !c.stable) chordFired_ = false;
  return n;
}

}  // namespace ui
}  // namespace rcl
