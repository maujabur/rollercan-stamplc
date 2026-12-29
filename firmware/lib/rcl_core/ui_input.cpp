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
  return n;
}

}  // namespace ui
}  // namespace rcl
