#include "ui_model.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "units.h"

namespace rcl {
namespace ui {

using proto::MotorMode;

namespace {

struct Cs {
  char b[16];
  explicit Cs(int32_t c) { formatCenti(b, sizeof b, c); }
};

// Passos de edição em centi. A repetição acelera (x10, x100) a partir do passo escolhido.
const int32_t kSpeedSteps[] = {1, 10, 100, 1000};       // 0.01, 0.1, 1, 10 RPM
const int32_t kPosSteps[] = {10, 100, 1000, 9000};      // 0.1, 1, 10, 90 graus
const int32_t kCurSteps[] = {10, 100, 1000};            // 0.1, 1, 10 mA

bool isControl(Screen s) { return s == Screen::Speed || s == Screen::Position || s == Screen::Current || s == Screen::Encoder; }

MotorMode modeFor(Screen s) {
  switch (s) {
    case Screen::Speed: return MotorMode::Speed;
    case Screen::Position: return MotorMode::Position;
    case Screen::Current: return MotorMode::Current;
    case Screen::Encoder: return MotorMode::Encoder;
    default: return MotorMode::Unknown;
  }
}

const char* modeShort(MotorMode m) {
  switch (m) {
    case MotorMode::Speed: return "SPEED";
    case MotorMode::Position: return "POSITION";
    case MotorMode::Current: return "CURRENT";
    case MotorMode::Encoder: return "ENCODER";
    default: return "?";
  }
}

void setLine(View& v, int i, Style st, const char* fmt, ...) __attribute__((format(printf, 4, 5)));
void setLine(View& v, int i, Style st, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(v.lines[i].text, kText, fmt, ap);
  va_end(ap);
  v.lines[i].style = st;
}

void hints(View& v, const char* a, const char* b, const char* c) {
  snprintf(v.hint[0], sizeof v.hint[0], "%s", a);
  snprintf(v.hint[1], sizeof v.hint[1], "%s", b);
  snprintf(v.hint[2], sizeof v.hint[2], "%s", c);
}

bool linkUp(const Snapshot& s) { return s.link == Link::Up; }
bool fresh(const Snapshot& s, uint32_t now) { return linkUp(s) && s.tele.valid && (now - s.tele.ms) <= kStaleMs; }

}  // namespace

const char* screenName(Screen s) {
  switch (s) {
    case Screen::Status: return "STATUS";
    case Screen::Speed: return "SPEED";
    case Screen::Position: return "POSITION";
    case Screen::Current: return "CURRENT";
    case Screen::Encoder: return "ENCODER";
    case Screen::Diag: return "DIAG";
    default: return "?";
  }
}

// ------------------------------------------------------------------ ações dos menus

enum class Act : uint8_t { Set, Mode, Enable, Disable, Back };

struct UiModel::Action {
  Act act;
  const char* label;
};

UiModel::UiModel() {}

int UiModel::actions(const Snapshot& s, const Action** out) const {
  static const Action setpoint[] = {{Act::Set, "SET"}, {Act::Mode, "MODE"}, {Act::Enable, "ENABLE"},
                                    {Act::Disable, "DISABLE"}, {Act::Back, "BACK"}};
  static const Action encoder[] = {{Act::Mode, "MODE"}, {Act::Enable, "ENABLE (haptic)"},
                                   {Act::Disable, "DISABLE"}, {Act::Back, "BACK"}};
  (void)s;
  if (screen_ == Screen::Encoder) {
    *out = encoder;
    return 4;
  }
  if (isControl(screen_)) {
    *out = setpoint;
    return 5;
  }
  *out = nullptr;
  return 0;
}

int32_t UiModel::stepValue() const {
  if (screen_ == Screen::Speed) return kSpeedSteps[stepIdx_];
  if (screen_ == Screen::Position) return kPosSteps[stepIdx_];
  return kCurSteps[stepIdx_];
}

int32_t UiModel::nextStep() const {
  const int i = (stepIdx_ + 1) % stepCount();
  if (screen_ == Screen::Speed) return kSpeedSteps[i];
  if (screen_ == Screen::Position) return kPosSteps[i];
  return kCurSteps[i];
}

int UiModel::stepCount() const {
  if (screen_ == Screen::Speed) return 4;
  if (screen_ == Screen::Position) return 4;
  return 3;
}

void UiModel::message(const char* text, Style st, uint32_t now) {
  snprintf(msg_, sizeof msg_, "%s", text);
  msgStyle_ = st;
  msgUntil_ = now + kMessageMs;
}

void UiModel::toNav() {
  mode_ = Mode::Nav;
  cursor_ = 0;
  editStale_ = false;
  confirmKind_ = 0;
}

void UiModel::startEdit(const Snapshot& s) {
  editRev_ = s.rev;
  editStale_ = false;
  stepIdx_ = screen_ == Screen::Speed ? 2 : 1;  // 1 RPM, 1 grau, 1 mA
  if (screen_ == Screen::Speed) editValue_ = s.speedTarget;
  else if (screen_ == Screen::Position) editValue_ = s.posTarget;
  else editValue_ = s.curTarget;
  mode_ = Mode::Edit;
}

void UiModel::clampEdit(const Snapshot& s) {
  int32_t lo, hi;
  if (screen_ == Screen::Speed) {
    lo = -s.limits.speedMax;
    hi = s.limits.speedMax;
  } else if (screen_ == Screen::Position) {
    lo = s.limits.posMin;
    hi = s.limits.posMax;
  } else {
    lo = -s.limits.currentMax;
    hi = s.limits.currentMax;
  }
  if (editValue_ < lo) editValue_ = lo;
  if (editValue_ > hi) editValue_ = hi;
}

void UiModel::stepEdit(int dir, uint8_t level, const Snapshot& s) {
  int64_t step = stepValue();
  if (level == 1) step *= 10;
  if (level >= 2) step *= 100;
  int64_t v = static_cast<int64_t>(editValue_) + dir * step;
  if (v > kCentiMax) v = kCentiMax;
  if (v < -static_cast<int64_t>(kCentiMax)) v = -static_cast<int64_t>(kCentiMax);
  editValue_ = static_cast<int32_t>(v);
  clampEdit(s);
}

Request UiModel::apply(const Snapshot& s, uint32_t now) {
  Request r;
  if (editStale_ || s.rev != editRev_) {
    editStale_ = true;
    message("STATE CHANGED: edit stale", Style::Warn, now);
    return r;
  }
  const char* verb = screen_ == Screen::Speed ? "SPEED" : (screen_ == Screen::Position ? "POSITION" : "CURRENT");
  char num[16];
  formatCenti(num, sizeof num, editValue_);
  snprintf(r.text, sizeof r.text, "%s %s", verb, num);
  r.submit = true;
  r.expectRev = editRev_;
  return r;
}

Request UiModel::activate(const Action& a, const Snapshot& s, uint32_t now) {
  Request r;
  switch (a.act) {
    case Act::Back:
      toNav();
      break;
    case Act::Disable:
      snprintf(r.text, sizeof r.text, "DISABLE");
      r.submit = true;
      r.urgent = true;
      toNav();
      break;
    case Act::Set:
      if (s.output != Output::On || s.mode != modeFor(screen_)) {
        message(s.mode != modeFor(screen_) ? "SET needs MODE first" : "SET needs ENABLE first", Style::Warn, now);
        break;
      }
      startEdit(s);
      break;
    case Act::Mode:
      if (s.mode == modeFor(screen_)) {
        message("mode already active", Style::Normal, now);
        break;
      }
      if (s.output != Output::Off) {
        message("MODE needs output OFF", Style::Warn, now);
        break;
      }
      mode_ = Mode::Confirm;
      confirmKind_ = 2;
      confirmYes_ = false;
      confirmRev_ = s.rev;
      break;
    case Act::Enable:
      if (s.mode != modeFor(screen_)) {
        message("ENABLE: select MODE first", Style::Warn, now);
        break;
      }
      if (s.output == Output::On) {
        message("already ENABLED", Style::Normal, now);
        break;
      }
      mode_ = Mode::Confirm;
      confirmKind_ = 1;
      confirmYes_ = false;
      confirmRev_ = s.rev;
      break;
  }
  return r;
}

// ------------------------------------------------------------------ eventos

Request UiModel::onEvent(const Event& ev, const Snapshot& s, uint32_t now) {
  Request r;
  // DISABLE global: B mantido, em qualquer tela e estado. Prioridade sobre todo o resto.
  if (ev.btn == Btn::B && ev.type == EvType::LongHold) {
    toNav();
    snprintf(r.text, sizeof r.text, "DISABLE");
    r.submit = true;
    r.urgent = true;
    message("DISABLE sent", Style::Danger, now);
    return r;
  }
  // A+C: troca o passo sem sair da edição (só em edição; ignorado nos demais estados).
  if (ev.type == EvType::Chord) {
    if (mode_ == Mode::Edit || mode_ == Mode::EditMenu) {
      stepIdx_ = (stepIdx_ + 1) % stepCount();
      mode_ = Mode::Edit;
    }
    return r;
  }
  const bool click = ev.type == EvType::Click;
  const bool prevKey = ev.btn == Btn::A, nextKey = ev.btn == Btn::C, selKey = ev.btn == Btn::B;
  if (ev.type == EvType::Repeat && mode_ != Mode::Edit) return r;  // repetição só altera valores

  switch (mode_) {
    case Mode::Nav: {
      if (!click) break;
      const int n = static_cast<int>(Screen::Count);
      if (prevKey) screen_ = static_cast<Screen>((static_cast<int>(screen_) + n - 1) % n);
      if (nextKey) screen_ = static_cast<Screen>((static_cast<int>(screen_) + 1) % n);
      if (selKey) {
        const Action* acts;
        if (actions(s, &acts) > 0) {
          if (!linkUp(s)) {
            message("no link: actions unavailable", Style::Warn, now);
          } else {
            mode_ = Mode::Menu;
            cursor_ = 0;
          }
        }
      }
      break;
    }
    case Mode::Menu: {
      if (!click) break;
      const Action* acts;
      int n = actions(s, &acts);
      if (prevKey) cursor_ = (cursor_ + n - 1) % n;
      if (nextKey) cursor_ = (cursor_ + 1) % n;
      if (selKey) return activate(acts[cursor_], s, now);
      break;
    }
    case Mode::Edit:
      if (prevKey) stepEdit(-1, ev.level, s);
      if (nextKey) stepEdit(+1, ev.level, s);
      if (selKey && click) {
        mode_ = Mode::EditMenu;
        cursor_ = 0;
      }
      break;
    case Mode::EditMenu: {
      if (!click) break;
      // itens: APPLY, STEP, CANCEL (desatualizado: RELOAD, CANCEL)
      const int n = editStale_ ? 2 : 3;
      if (prevKey) cursor_ = (cursor_ + n - 1) % n;
      if (nextKey) cursor_ = (cursor_ + 1) % n;
      if (selKey) {
        if (editStale_) {
          if (cursor_ == 0) startEdit(s);  // RELOAD: recomeça a partir do estado atual
          else toNav();
          break;
        }
        if (cursor_ == 0) {
          r = apply(s, now);
          if (r.submit) toNav();
          else mode_ = Mode::EditMenu;
        } else if (cursor_ == 1) {
          stepIdx_ = (stepIdx_ + 1) % stepCount();  // troca o passo e volta a editar
          mode_ = Mode::Edit;
        } else {
          toNav();
          message("edit cancelled", Style::Normal, now);
        }
      }
      break;
    }
    case Mode::Confirm:
      if (!click) break;
      if (prevKey || nextKey) confirmYes_ = !confirmYes_;
      if (selKey) {
        if (confirmYes_) {
          if (confirmKind_ == 1) snprintf(r.text, sizeof r.text, "ENABLE");
          else snprintf(r.text, sizeof r.text, "MODE %s", modeShort(modeFor(screen_)));
          r.submit = true;
          r.expectRev = confirmRev_;
        }
        toNav();
      }
      break;
  }
  return r;
}

void UiModel::onTick(const Snapshot& s, uint32_t now) {
  if (mode_ != Mode::Nav && !linkUp(s)) {
    toNav();
    message("LINK LOST: edit cancelled", Style::Danger, now);
    return;
  }
  if ((mode_ == Mode::Edit || mode_ == Mode::EditMenu) && s.rev != editRev_) editStale_ = true;
  if (mode_ == Mode::Confirm && s.rev != confirmRev_) {
    toNav();
    message("STATE CHANGED: confirm cancelled", Style::Warn, now);
  }
}

void UiModel::onResult(bool ok, const char* text, uint32_t now) {
  pending_ = false;
  message(text, ok ? Style::Normal : Style::Danger, now);
}

void UiModel::onSubmitted(bool queued, uint32_t now) {
  pending_ = queued;
  if (!queued) message("BUSY: queue full, retry", Style::Danger, now);
}

// ------------------------------------------------------------------ desenho (texto)

void UiModel::render(const Snapshot& s, uint32_t now, View& v) const {
  memset(&v, 0, sizeof v);
  snprintf(v.title, sizeof v.title, "%s", screenName(screen_));
  v.linkOk = linkUp(s);
  snprintf(v.link, sizeof v.link, "%s", s.link == Link::Up ? "CAN UP" : (s.link == Link::Lost ? "CAN LOST" : "CAN ?"));
  v.out = s.disableUnconfirmed ? OutBadge::Unconfirmed
                               : (s.output == Output::On ? OutBadge::On : (s.output == Output::Off ? OutBadge::Off : OutBadge::Unknown));
  v.mode = mode_;
  const bool fr = fresh(s, now);
  const Style tv = fr ? Style::Value : Style::Dim;  // valores medidos
  const Snapshot::Telemetry& t = s.tele;
  char spd[16], pos[16], cur[16], vin[16];
  formatCenti(spd, sizeof spd, t.speed);
  formatCenti(pos, sizeof pos, t.pos);
  formatCenti(cur, sizeof cur, t.current);
  formatCenti(vin, sizeof vin, t.vin);
  const char* st = fr ? "" : (t.valid ? " (stale)" : " (n/a)");
  if (!t.valid) {
    snprintf(spd, sizeof spd, "--");
    snprintf(pos, sizeof pos, "--");
    snprintf(cur, sizeof cur, "--");
    snprintf(vin, sizeof vin, "--");
  }

  if (mode_ == Mode::Menu) {
    const Action* acts;
    int n = actions(s, &acts);
    setLine(v, 0, Style::Normal, "%s: select action", screenName(screen_));
    for (int i = 0; i < n && i + 1 < kLines; ++i) {
      bool en = true;
      if (acts[i].act == Act::Set) en = s.output == Output::On && s.mode == modeFor(screen_);
      if (acts[i].act == Act::Mode) en = s.output == Output::Off && s.mode != modeFor(screen_);
      if (acts[i].act == Act::Enable) en = s.output != Output::On && s.mode == modeFor(screen_);
      char label[24];
      if (acts[i].act == Act::Mode) snprintf(label, sizeof label, "MODE %s", modeShort(modeFor(screen_)));
      else snprintf(label, sizeof label, "%s", acts[i].label);
      setLine(v, i + 1, i == cursor_ ? Style::Cursor : (en ? Style::Normal : Style::Disabled), "%s %s", i == cursor_ ? ">" : " ",
              label);
    }
    hints(v, "< UP", "SELECT", "DOWN >");
  } else if (mode_ == Mode::Confirm) {
    if (confirmKind_ == 1) {
      setLine(v, 0, Style::Danger, "ENABLE OUTPUT?");
      setLine(v, 1, Style::Normal, "mode %s, setpoint neutral", modeShort(s.mode));
      if (screen_ == Screen::Position) setLine(v, 2, Style::Warn, "POS mode: no speed limit");
      if (screen_ == Screen::Encoder) setLine(v, 2, Style::Warn, "haptic torque when ON");
    } else {
      setLine(v, 0, Style::Warn, "SET MODE %s?", modeShort(modeFor(screen_)));
      setLine(v, 1, Style::Normal, "setpoints reset to neutral");
    }
    setLine(v, 4, confirmYes_ ? Style::Normal : Style::Cursor, "%s NO", confirmYes_ ? " " : ">");
    setLine(v, 5, confirmYes_ ? Style::Cursor : Style::Normal, "%s YES", confirmYes_ ? ">" : " ");
    hints(v, "< TOGGLE", "CONFIRM", "TOGGLE >");
  } else if (mode_ == Mode::Edit || mode_ == Mode::EditMenu) {
    const char* unit = screen_ == Screen::Speed ? "rpm" : (screen_ == Screen::Position ? "deg" : "mA");
    const int32_t tgt = screen_ == Screen::Speed ? s.speedTarget : (screen_ == Screen::Position ? s.posTarget : s.curTarget);
    const char* act = screen_ == Screen::Speed ? spd : (screen_ == Screen::Position ? pos : cur);
    setLine(v, 0, editStale_ ? Style::Warn : Style::Edit, "NEW %s %s", Cs(editValue_).b, unit);
    setLine(v, 1, Style::Normal, "cmd %s  step %s", Cs(tgt).b, Cs(stepValue()).b);
    setLine(v, 2, tv, "meas %s %s%s", act, unit, st);
    if (mode_ == Mode::EditMenu) {
      if (editStale_) {
        setLine(v, 3, cursor_ == 0 ? Style::Cursor : Style::Normal, "%s RELOAD", cursor_ == 0 ? ">" : " ");
        setLine(v, 4, cursor_ == 1 ? Style::Cursor : Style::Normal, "%s CANCEL", cursor_ == 1 ? ">" : " ");
      } else {
        setLine(v, 3, cursor_ == 0 ? Style::Cursor : Style::Normal, "%s APPLY", cursor_ == 0 ? ">" : " ");
        setLine(v, 4, cursor_ == 1 ? Style::Cursor : Style::Normal, "%s STEP %s -> %s", cursor_ == 1 ? ">" : " ",
                Cs(stepValue()).b, Cs(nextStep()).b);
        setLine(v, 5, cursor_ == 2 ? Style::Cursor : Style::Normal, "%s CANCEL", cursor_ == 2 ? ">" : " ");
      }
      hints(v, "< UP", "SELECT", "DOWN >");
    } else {
      setLine(v, 3, Style::Dim, "A+C = change step");
      setLine(v, 4, Style::Dim, "not sent until APPLY");
      hints(v, "- DEC", "MENU", "INC +");
    }
    if (editStale_) {
      snprintf(v.alert, sizeof v.alert, "CHANGED ELSEWHERE: RELOAD/CANCEL");
      v.alertStyle = Style::Warn;
    }
  } else {
    // Nav: conteúdo da tela
    switch (screen_) {
      case Screen::Status: {
        setLine(v, 0, Style::Normal, "ID 0x%02X  mode %s", s.target, modeShort(s.mode));
        setLine(v, 1, tv, "SPD %s rpm%s", spd, st);
        setLine(v, 2, tv, "POS %s deg", pos);
        setLine(v, 3, tv, "CUR %s mA", cur);
        if (t.valid) setLine(v, 4, tv, "VIN %s V  T %ld C", vin, static_cast<long>(t.temp));
        else setLine(v, 4, Style::Dim, "VIN --  T --");
        char fl[24];
        if (!s.faultKnown) snprintf(fl, sizeof fl, "unknown(fw<V3)");
        else if (!s.fault) snprintf(fl, sizeof fl, "none");
        else snprintf(fl, sizeof fl, "%s%s%s", (s.fault & 1) ? "OV " : "", (s.fault & 2) ? "STALL " : "", (s.fault & 4) ? "RANGE" : "");
        // Firmware legado: os bits vêm da resposta ao último comando, não de uma consulta atual.
        setLine(v, 5, s.faultKnown && s.fault ? Style::Danger : Style::Normal, "FAULT %s%s", fl,
                s.faultKnown && s.legacyFw ? " (last cmd)" : "");
        break;
      }
      case Screen::Speed:
        setLine(v, 0, Style::Normal, "cmd  %s rpm", Cs(s.speedTarget).b);
        setLine(v, 1, tv, "meas %s rpm%s", spd, st);
        setLine(v, 2, Style::Normal, "I lim %s mA", Cs(s.limits.currentMax).b);
        setLine(v, 3, Style::Normal, "spd lim %s rpm", Cs(s.limits.speedMax).b);
        setLine(v, 4, s.mode == MotorMode::Speed ? Style::Normal : Style::Warn, "motor mode %s", modeShort(s.mode));
        break;
      case Screen::Position: {
        setLine(v, 0, Style::Normal, "cmd  %s deg", Cs(s.posTarget).b);
        setLine(v, 1, tv, "meas %s deg%s", pos, st);
        if (t.valid) setLine(v, 2, tv, "err  %s deg", Cs(s.posTarget - t.pos).b);
        else setLine(v, 2, Style::Dim, "err  --");
        setLine(v, 3, Style::Normal, "I lim %s mA", Cs(s.limits.currentMax).b);
        setLine(v, 4, s.mode == MotorMode::Position ? Style::Normal : Style::Warn, "motor mode %s", modeShort(s.mode));
        setLine(v, 5, Style::Warn, "NO SPEED LIMIT IN POS MODE");
        break;
      }
      case Screen::Current:
        setLine(v, 0, Style::Normal, "cmd  %s mA", Cs(s.curTarget).b);
        setLine(v, 1, tv, "meas %s mA%s", cur, st);
        setLine(v, 2, tv, "spd  %s rpm", spd);
        setLine(v, 3, Style::Normal, "I lim %s mA", Cs(s.limits.currentMax).b);
        setLine(v, 4, s.mode == MotorMode::Current ? Style::Normal : Style::Warn, "motor mode %s", modeShort(s.mode));
        setLine(v, 5, Style::Dim, "no speed limit in motor");
        break;
      case Screen::Encoder: {
        if (s.mode != MotorMode::Encoder) setLine(v, 0, Style::Dim, "detents -- (mode %s)", modeShort(s.mode));
        else if (t.encoderValid) setLine(v, 0, tv, "detents %ld%s", static_cast<long>(t.encoder), st);
        else setLine(v, 0, Style::Dim, "detents --");
        setLine(v, 1, Style::Dim, "~43.8/rev, not an angle");
        setLine(v, 2, Style::Dim, "angle: n/a (not validated)");
        const bool haptic = s.mode == MotorMode::Encoder && s.output == Output::On;
        setLine(v, 3, haptic ? Style::Warn : Style::Normal, "HAPTIC %s", haptic ? "ON (detent torque)" : "OFF");
        setLine(v, 4, s.mode == MotorMode::Encoder ? Style::Normal : Style::Warn, "motor mode %s", modeShort(s.mode));
        break;
      }
      case Screen::Diag: {
        const BusDiag& d = s.diag;
        setLine(v, 0, Style::Normal, "%s %lu bps %s", d.state ? d.state : "?", static_cast<unsigned long>(d.bitrate),
                s.link == Link::Up ? "UP" : (s.link == Link::Lost ? "LOST" : "?"));
        setLine(v, 1, Style::Normal, "tx %lu rx %lu", static_cast<unsigned long>(d.framesTx), static_cast<unsigned long>(d.framesRx));
        setLine(v, 2, d.timeouts ? Style::Warn : Style::Normal, "timeouts %lu fail %lu", static_cast<unsigned long>(d.timeouts),
                static_cast<unsigned long>(s.failStreak));
        setLine(v, 3, d.busErrors ? Style::Warn : Style::Normal, "bus err %lu txe %lu rxe %lu", static_cast<unsigned long>(d.busErrors),
                static_cast<unsigned long>(d.txErrCounter), static_cast<unsigned long>(d.rxErrCounter));
        setLine(v, 4, Style::Normal, "RC fw %s  PLC %s", s.link == Link::Up ? (s.legacyFw ? "<V3" : "V3+") : "?", fw_);
        if (s.hostSupplyValid) setLine(v, 5, Style::Normal, "PLC in %s V", Cs(s.hostSupply).b);
        else setLine(v, 5, Style::Dim, "PLC in --");
        break;
      }
      default:
        break;
    }
    if (isControl(screen_)) hints(v, "< PREV", "MENU hold:OFF", "NEXT >");
    else hints(v, "< PREV", "hold: OFF", "NEXT >");
  }

  // Alertas: o mais grave vence. Mensagens de resultado aparecem quando não há alerta de segurança.
  if (s.disableUnconfirmed) {
    snprintf(v.alert, sizeof v.alert, "OFF NOT CONFIRMED: CUT POWER");
    v.alertStyle = Style::Danger;
  } else if (s.link == Link::Lost) {
    snprintf(v.alert, sizeof v.alert, "CAN LINK LOST");
    v.alertStyle = Style::Danger;
  } else if (s.faultKnown && s.fault) {
    snprintf(v.alert, sizeof v.alert, "MOTOR FAULT: see ERRORS / CLEAR");
    v.alertStyle = Style::Danger;
  } else if (!v.alert[0] && now < msgUntil_) {
    snprintf(v.alert, sizeof v.alert, "%s", msg_);
    v.alertStyle = msgStyle_;
  } else if (!v.alert[0] && pending_) {
    snprintf(v.alert, sizeof v.alert, "...");
  } else if (!v.alert[0] && s.hostSupplyValid && (s.hostSupply < kVinMinCenti || s.hostSupply > kVinMaxCenti)) {
    snprintf(v.alert, sizeof v.alert, "SUPPLY %s V: need 6-16 V", Cs(s.hostSupply).b);
    v.alertStyle = Style::Warn;
  }
}

}  // namespace ui
}  // namespace rcl
