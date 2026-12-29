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

// Passos de edição em centi. A repetição acelera (x10, x100) a partir do passo escolhido; A+C troca o passo.
const int32_t kSpeedSteps[] = {1, 10, 100, 1000};    // 0.01, 0.1, 1, 10 RPM
const int32_t kPosSteps[] = {10, 100, 1000, 9000};   // 0.1, 1, 10, 90 graus
const int32_t kCurSteps[] = {10, 100, 1000};         // 0.1, 1, 10 mA

bool isMotion(Screen s) { return s == Screen::Speed || s == Screen::Position || s == Screen::Current || s == Screen::Encoder; }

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

// Texto de posição em voltas + residual: "1076 rev + 283.00".
void turnsText(int32_t absC, char* buf, size_t n) {
  int32_t t, r;
  turnsResidual(absC, t, r);
  char rs[16];
  formatCenti(rs, sizeof rs, r);
  snprintf(buf, n, "%ld rev + %s", static_cast<long>(t), rs);
}

}  // namespace

const char* screenName(Screen s) {
  switch (s) {
    case Screen::Status: return "STATUS";
    case Screen::Speed: return "SPEED";
    case Screen::Position: return "POSITION";
    case Screen::Current: return "CURRENT";
    case Screen::Encoder: return "ENCODER";
    case Screen::Limits: return "LIMITS";
    case Screen::Diag: return "DIAG";
    default: return "?";
  }
}

// ------------------------------------------------------------------ ações dos menus

enum class Act : uint8_t {
  Set, Mode, Enable, Disable, Back,
  Coord, Zero, ZeroClear,                 // POSITION (002A)
  SetLimCur, SetLimMin, SetLimMax, Center  // LIMITS (002A)
};

struct UiModel::Action {
  Act act;
  const char* label;
};

UiModel::UiModel() {}

bool UiModel::relActive(const Snapshot& s) const { return coordRel_ && s.zeroValid; }

int UiModel::actions(const Snapshot& s, const Action** out) const {
  static const Action setpoint[] = {{Act::Set, "SET"}, {Act::Mode, "MODE"}, {Act::Enable, "ENABLE"},
                                    {Act::Disable, "DISABLE"}, {Act::Back, "BACK"}};
  static const Action position[] = {{Act::Set, "SET"},         {Act::Coord, "COORD"},   {Act::Zero, "ZERO"},
                                    {Act::ZeroClear, "ZERO CLEAR"}, {Act::Mode, "MODE"}, {Act::Enable, "ENABLE"},
                                    {Act::Disable, "DISABLE"}, {Act::Back, "BACK"}};
  static const Action encoder[] = {{Act::Mode, "MODE"}, {Act::Enable, "ENABLE (haptic)"},
                                   {Act::Disable, "DISABLE"}, {Act::Back, "BACK"}};
  static const Action limits[] = {{Act::SetLimCur, "SET I LIM"}, {Act::SetLimMin, "SET POS MIN"},
                                  {Act::SetLimMax, "SET POS MAX"}, {Act::Center, "CENTER LIMITS"},
                                  {Act::Coord, "COORD"},           {Act::Back, "BACK"}};
  (void)s;
  switch (screen_) {
    case Screen::Encoder: *out = encoder; return 4;
    case Screen::Position: *out = position; return 8;
    case Screen::Limits: *out = limits; return 6;
    case Screen::Speed:
    case Screen::Current: *out = setpoint; return 5;
    default: *out = nullptr; return 0;
  }
}

// Disponibilidade de uma ação e o motivo, se indisponível (mostrado ao selecionar).
bool UiModel::actionEnabled(const Action& a, const Snapshot& s, const char** why) const {
  const bool off = s.output == Output::Off;
  const char* w = nullptr;
  switch (a.act) {
    case Act::Set:
      if (s.mode != modeFor(screen_)) w = "SET needs MODE first";
      else if (s.output != Output::On) w = "SET needs ENABLE first";
      break;
    case Act::Mode:
      if (s.mode == modeFor(screen_)) w = "mode already active";
      else if (!off) w = "MODE needs output OFF";
      break;
    case Act::Enable:
      if (s.mode != modeFor(screen_)) w = "ENABLE: select MODE first";
      else if (s.output == Output::On) w = "already ENABLED";
      break;
    case Act::Coord:
      if (!s.zeroValid) w = "no ZERO: absolute only";
      break;
    case Act::Zero:
      if (!off) w = "ZERO needs output OFF";
      break;
    case Act::ZeroClear:
      if (!s.zeroValid) w = "no ZERO to clear";
      else if (!off) w = "ZERO CLEAR needs output OFF";
      break;
    case Act::SetLimCur:
    case Act::SetLimMin:
    case Act::SetLimMax:
      if (!off) w = "LIMITS need output OFF";
      break;
    case Act::Center:
      if (!off) w = "LIMITS need output OFF";
      else if (!s.zeroValid) w = "CENTER needs a valid ZERO";
      break;
    default:
      break;
  }
  if (why) *why = w;
  return w == nullptr;
}

void UiModel::actionLabel(const Action& a, const Snapshot& s, char* buf, size_t n) const {
  switch (a.act) {
    case Act::Mode: snprintf(buf, n, "MODE %s", modeShort(modeFor(screen_))); break;
    case Act::Set:
      if (screen_ == Screen::Position) snprintf(buf, n, "SET %s", relActive(s) ? "REL" : "ABS");
      else snprintf(buf, n, "SET");
      break;
    case Act::Coord: snprintf(buf, n, "USE %s", relActive(s) ? "ABS" : "REL"); break;
    case Act::SetLimMin:
    case Act::SetLimMax:
      snprintf(buf, n, "%s %s", a.label, relActive(s) ? "REL" : "ABS");
      break;
    default: snprintf(buf, n, "%s", a.label); break;
  }
}

const int32_t* UiModel::steps() const {
  switch (target_) {
    case Target::Speed: return kSpeedSteps;
    case Target::Current:
    case Target::LimCurrent: return kCurSteps;
    default: return kPosSteps;
  }
}

int UiModel::stepCount() const {
  return (target_ == Target::Current || target_ == Target::LimCurrent) ? 3 : 4;
}

int32_t UiModel::stepValue() const { return steps()[stepIdx_ % stepCount()]; }
int32_t UiModel::nextStep() const { return steps()[(stepIdx_ + 1) % stepCount()]; }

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

void UiModel::openConfirm(int kind, const Snapshot& s) {
  mode_ = Mode::Confirm;
  confirmKind_ = kind;
  confirmYes_ = false;
  confirmRev_ = s.rev;
}

// Valor inicial e passo padrão de cada alvo; a revisão guardada detecta mudanças externas.
void UiModel::startEdit(Target t, const Snapshot& s) {
  target_ = t;
  editRev_ = s.rev;
  editStale_ = false;
  stepIdx_ = (t == Target::Speed) ? 2 : 1;  // 1 RPM, 1 grau, 1 mA
  int32_t v = 0;
  switch (t) {
    case Target::Speed: v = s.speedTarget; break;
    case Target::Current: v = s.curTarget; break;
    case Target::PosAbs: v = s.posTarget; break;
    case Target::PosRel: if (!absToRel(s.zeroAbs, s.posTarget, v)) v = 0; break;
    case Target::LimCurrent: v = s.limits.currentMax; break;
    case Target::LimMinAbs: v = s.limits.posMin; break;
    case Target::LimMaxAbs: v = s.limits.posMax; break;
    case Target::LimMinRel: if (!absToRel(s.zeroAbs, s.limits.posMin, v)) v = 0; break;
    case Target::LimMaxRel: if (!absToRel(s.zeroAbs, s.limits.posMax, v)) v = 0; break;
    case Target::CenterHalf: v = 0; break;  // largura definida explicitamente pelo operador
  }
  editValue_ = v;
  mode_ = Mode::Edit;
}

void UiModel::clampEdit(const Snapshot& s) {
  int32_t lo = -kCentiMax, hi = kCentiMax;
  switch (target_) {
    case Target::Speed: lo = -s.limits.speedMax; hi = s.limits.speedMax; break;
    case Target::Current: lo = -s.limits.currentMax; hi = s.limits.currentMax; break;
    case Target::PosAbs: lo = s.limits.posMin; hi = s.limits.posMax; break;
    case Target::PosRel:
      if (!absToRel(s.zeroAbs, s.limits.posMin, lo)) lo = -kCentiMax;
      if (!absToRel(s.zeroAbs, s.limits.posMax, hi)) hi = kCentiMax;
      break;
    case Target::LimCurrent: lo = 0; hi = kCeilingLimits.currentMax; break;
    case Target::LimMinAbs:
    case Target::LimMaxAbs: lo = kCeilingLimits.posMin; hi = kCeilingLimits.posMax; break;
    case Target::LimMinRel:
    case Target::LimMaxRel:
      if (!absToRel(s.zeroAbs, kCeilingLimits.posMin, lo)) lo = -kCentiMax;
      if (!absToRel(s.zeroAbs, kCeilingLimits.posMax, hi)) hi = kCentiMax;
      break;
    case Target::CenterHalf: lo = 0; hi = static_cast<int32_t>(kMaxWindowWidth / 2); break;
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

// Comando da CLI correspondente à edição (mesma sintaxe; o Controller valida tudo de novo).
bool UiModel::buildEditCommand(const Snapshot& s, char* buf, size_t n) const {
  char a[16], b[16];
  formatCenti(a, sizeof a, editValue_);
  switch (target_) {
    case Target::Speed: snprintf(buf, n, "SPEED %s", a); return true;
    case Target::Current: snprintf(buf, n, "CURRENT %s", a); return true;
    case Target::PosAbs: snprintf(buf, n, "POSITION %s", a); return true;
    case Target::PosRel: snprintf(buf, n, "RPOS %s", a); return true;
    case Target::LimCurrent: snprintf(buf, n, "LIMIT CURRENT %s", a); return true;
    case Target::LimMinAbs: formatCenti(b, sizeof b, s.limits.posMax); snprintf(buf, n, "LIMIT POSITION %s %s", a, b); return true;
    case Target::LimMaxAbs: formatCenti(b, sizeof b, s.limits.posMin); snprintf(buf, n, "LIMIT POSITION %s %s", b, a); return true;
    case Target::LimMinRel:
    case Target::LimMaxRel: {
      int32_t other;
      if (!absToRel(s.zeroAbs, target_ == Target::LimMinRel ? s.limits.posMax : s.limits.posMin, other)) return false;
      formatCenti(b, sizeof b, other);
      if (target_ == Target::LimMinRel) snprintf(buf, n, "LIMIT RPOS %s %s", a, b);
      else snprintf(buf, n, "LIMIT RPOS %s %s", b, a);
      return true;
    }
    case Target::CenterHalf: snprintf(buf, n, "LIMIT CENTER %s", a); return true;
  }
  return false;
}

static bool isLimitTarget(UiModel::Target t) {
  return t == UiModel::Target::LimCurrent || t == UiModel::Target::LimMinAbs || t == UiModel::Target::LimMaxAbs ||
         t == UiModel::Target::LimMinRel || t == UiModel::Target::LimMaxRel || t == UiModel::Target::CenterHalf;
}

Request UiModel::apply(const Snapshot& s, uint32_t now) {
  Request r;
  if (editStale_ || s.rev != editRev_) {
    editStale_ = true;
    message("STATE CHANGED: edit stale", Style::Warn, now);
    return r;
  }
  if (target_ == Target::CenterHalf && editValue_ <= 0) {
    message("set a half width > 0", Style::Warn, now);
    return r;
  }
  char cmd[32];
  if (!buildEditCommand(s, cmd, sizeof cmd)) {
    message("value not representable", Style::Warn, now);
    return r;
  }
  if (isLimitTarget(target_)) {  // limites: confirmação explícita mostrando o resultado
    snprintf(confirmCmd_, sizeof confirmCmd_, "%s", cmd);
    mode_ = Mode::Confirm;
    confirmKind_ = 3;
    confirmYes_ = false;
    confirmRev_ = editRev_;  // a confirmação continua presa à revisão do início da edição
    return r;
  }
  snprintf(r.text, sizeof r.text, "%s", cmd);
  r.submit = true;
  r.expectRev = editRev_;
  return r;
}

Request UiModel::activate(const Action& a, const Snapshot& s, uint32_t now) {
  Request r;
  const char* why = nullptr;
  if (!actionEnabled(a, s, &why) && a.act != Act::Disable && a.act != Act::Back) {
    // Ação indisponível: explica o motivo e não faz nada.
    const bool info = (a.act == Act::Mode && s.mode == modeFor(screen_)) || (a.act == Act::Enable && s.output == Output::On);
    message(why, info ? Style::Normal : Style::Warn, now);
    return r;
  }
  switch (a.act) {
    case Act::Back: toNav(); break;
    case Act::Disable:
      snprintf(r.text, sizeof r.text, "DISABLE");
      r.submit = true;
      r.urgent = true;
      toNav();
      break;
    case Act::Set:
      if (screen_ == Screen::Speed) startEdit(Target::Speed, s);
      else if (screen_ == Screen::Current) startEdit(Target::Current, s);
      else startEdit(relActive(s) ? Target::PosRel : Target::PosAbs, s);
      break;
    case Act::Coord:
      coordRel_ = !relActive(s);
      message(coordRel_ ? "editing in REL" : "editing in ABS", Style::Normal, now);
      break;
    case Act::Mode: openConfirm(2, s); break;
    case Act::Enable: openConfirm(1, s); break;
    case Act::Zero: openConfirm(4, s); break;
    case Act::ZeroClear: openConfirm(5, s); break;
    case Act::SetLimCur: startEdit(Target::LimCurrent, s); break;
    case Act::SetLimMin: startEdit(relActive(s) ? Target::LimMinRel : Target::LimMinAbs, s); break;
    case Act::SetLimMax: startEdit(relActive(s) ? Target::LimMaxRel : Target::LimMaxAbs, s); break;
    case Act::Center: startEdit(Target::CenterHalf, s); break;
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
          if (cursor_ == 0) {
            // RELOAD: recomeça a partir do estado atual. Se a referência sumiu, a edição REL não é retomada.
            if ((target_ == Target::PosRel || target_ == Target::LimMinRel || target_ == Target::LimMaxRel ||
                 target_ == Target::CenterHalf) && !s.zeroValid) {
              toNav();
              message("ZERO lost: edit cancelled", Style::Warn, now);
            } else {
              startEdit(target_, s);
            }
          } else {
            toNav();
          }
          break;
        }
        if (cursor_ == 0) {
          r = apply(s, now);
          if (r.submit) toNav();
          else if (mode_ != Mode::Confirm) mode_ = Mode::EditMenu;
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
          switch (confirmKind_) {
            case 1: snprintf(r.text, sizeof r.text, "ENABLE"); break;
            case 2: snprintf(r.text, sizeof r.text, "MODE %s", modeShort(modeFor(screen_))); break;
            case 3: snprintf(r.text, sizeof r.text, "%s", confirmCmd_); break;
            case 4: snprintf(r.text, sizeof r.text, "ZERO"); break;
            case 5: snprintf(r.text, sizeof r.text, "ZERO CLEAR"); break;
            default: break;
          }
          r.submit = r.text[0] != '\0';
          r.expectRev = confirmRev_;
        } else if (confirmKind_ == 3) {
          message("limits unchanged", Style::Normal, now);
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

namespace {
const char* targetLabel(UiModel::Target t) {
  switch (t) {
    case UiModel::Target::Speed: return "SPEED";
    case UiModel::Target::Current: return "CURRENT";
    case UiModel::Target::PosAbs: return "POS ABS";
    case UiModel::Target::PosRel: return "POS REL";
    case UiModel::Target::LimCurrent: return "I LIM";
    case UiModel::Target::LimMinAbs: return "MIN ABS";
    case UiModel::Target::LimMaxAbs: return "MAX ABS";
    case UiModel::Target::LimMinRel: return "MIN REL";
    case UiModel::Target::LimMaxRel: return "MAX REL";
    case UiModel::Target::CenterHalf: return "HALF";
  }
  return "?";
}
const char* targetUnit(UiModel::Target t) {
  switch (t) {
    case UiModel::Target::Speed: return "rpm";
    case UiModel::Target::Current:
    case UiModel::Target::LimCurrent: return "mA";
    default: return "deg";
  }
}
}  // namespace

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
    // Janela de até 5 itens que acompanha o cursor (menus maiores rolam).
    const int visible = kLines - 1;
    int first = cursor_ - visible + 1;
    if (first < 0) first = 0;
    for (int k = 0; k < visible && first + k < n; ++k) {
      const int i = first + k;
      char label[24];
      actionLabel(acts[i], s, label, sizeof label);
      const bool en = actionEnabled(acts[i], s, nullptr) || acts[i].act == Act::Disable || acts[i].act == Act::Back;
      setLine(v, k + 1, i == cursor_ ? Style::Cursor : (en ? Style::Normal : Style::Disabled), "%s %s", i == cursor_ ? ">" : " ",
              label);
    }
    if (n > visible && now >= msgUntil_) {  // mensagens de motivo têm prioridade sobre o contador
      snprintf(v.alert, sizeof v.alert, "item %d/%d", cursor_ + 1, n);
      v.alertStyle = Style::Dim;
    }
    hints(v, "< UP", "SELECT", "DOWN >");
  } else if (mode_ == Mode::Confirm) {
    switch (confirmKind_) {
      case 1:
        setLine(v, 0, Style::Danger, "ENABLE OUTPUT?");
        setLine(v, 1, Style::Normal, "mode %s, setpoint neutral", modeShort(s.mode));
        if (screen_ == Screen::Position) setLine(v, 2, Style::Warn, "POS mode: no speed limit");
        if (screen_ == Screen::Encoder) setLine(v, 2, Style::Warn, "haptic torque when ON");
        break;
      case 2:
        setLine(v, 0, Style::Warn, "SET MODE %s?", modeShort(modeFor(screen_)));
        setLine(v, 1, Style::Normal, "setpoints reset to neutral");
        break;
      case 3:
        setLine(v, 0, Style::Warn, "APPLY LIMIT?");
        setLine(v, 1, Style::Normal, "%s", confirmCmd_);
        if (target_ == Target::CenterHalf && s.zeroValid) {
          int32_t lo, hi;
          if (relToAbs(s.zeroAbs, -editValue_, lo) && relToAbs(s.zeroAbs, editValue_, hi))
            setLine(v, 2, Style::Normal, "abs %s..%s", Cs(lo).b, Cs(hi).b);
          setLine(v, 3, Style::Normal, "rel %s..%s", Cs(-editValue_).b, Cs(editValue_).b);
        } else {
          setLine(v, 2, Style::Dim, "stored as absolute");
        }
        break;
      case 4:
        setLine(v, 0, Style::Warn, "SET ZERO HERE?");
        if (t.valid) setLine(v, 1, Style::Normal, "abs %s deg", pos);
        setLine(v, 2, Style::Dim, "host only; limits unchanged");
        break;
      case 5:
        setLine(v, 0, Style::Warn, "CLEAR ZERO?");
        setLine(v, 1, Style::Dim, "REL unavailable after this");
        break;
      default:
        break;
    }
    setLine(v, 4, confirmYes_ ? Style::Normal : Style::Cursor, "%s NO", confirmYes_ ? " " : ">");
    setLine(v, 5, confirmYes_ ? Style::Cursor : Style::Normal, "%s YES", confirmYes_ ? ">" : " ");
    hints(v, "< TOGGLE", "CONFIRM", "TOGGLE >");
  } else if (mode_ == Mode::Edit || mode_ == Mode::EditMenu) {
    const char* unit = targetUnit(target_);
    setLine(v, 0, editStale_ ? Style::Warn : Style::Edit, "NEW %s %s %s", targetLabel(target_), Cs(editValue_).b, unit);
    // Valor atual (comandado ou limite) e medido, na mesma coordenada da edição.
    int32_t curVal = 0;
    bool haveCur = true;
    switch (target_) {
      case Target::Speed: curVal = s.speedTarget; break;
      case Target::Current: curVal = s.curTarget; break;
      case Target::PosAbs: curVal = s.posTarget; break;
      case Target::PosRel: haveCur = absToRel(s.zeroAbs, s.posTarget, curVal); break;
      case Target::LimCurrent: curVal = s.limits.currentMax; break;
      case Target::LimMinAbs: curVal = s.limits.posMin; break;
      case Target::LimMaxAbs: curVal = s.limits.posMax; break;
      case Target::LimMinRel: haveCur = absToRel(s.zeroAbs, s.limits.posMin, curVal); break;
      case Target::LimMaxRel: haveCur = absToRel(s.zeroAbs, s.limits.posMax, curVal); break;
      case Target::CenterHalf: haveCur = false; break;
    }
    if (haveCur) setLine(v, 1, Style::Normal, "%s %s  step %s", isLimitTarget(target_) ? "now" : "cmd", Cs(curVal).b, Cs(stepValue()).b);
    else setLine(v, 1, Style::Normal, "step %s", Cs(stepValue()).b);
    if (target_ == Target::Speed) setLine(v, 2, tv, "meas %s rpm%s", spd, st);
    else if (target_ == Target::Current) setLine(v, 2, tv, "meas %s mA%s", cur, st);
    else if (target_ == Target::PosAbs) setLine(v, 2, tv, "meas ABS %s deg%s", pos, st);
    else if (target_ == Target::PosRel) {
      int32_t rel;
      if (t.valid && absToRel(s.zeroAbs, t.pos, rel)) setLine(v, 2, tv, "meas REL %s deg%s", Cs(rel).b, st);
      else setLine(v, 2, Style::Dim, "meas REL --");
    } else if (target_ == Target::CenterHalf) {
      setLine(v, 2, Style::Dim, "window = ZERO +- half");
    } else {
      setLine(v, 2, Style::Dim, "output must stay OFF");
    }
    if (mode_ == Mode::EditMenu) {
      const char* first = isLimitTarget(target_) ? "APPLY (confirm)" : "APPLY";
      if (editStale_) {
        setLine(v, 3, cursor_ == 0 ? Style::Cursor : Style::Normal, "%s RELOAD", cursor_ == 0 ? ">" : " ");
        setLine(v, 4, cursor_ == 1 ? Style::Cursor : Style::Normal, "%s CANCEL", cursor_ == 1 ? ">" : " ");
      } else {
        setLine(v, 3, cursor_ == 0 ? Style::Cursor : Style::Normal, "%s %s", cursor_ == 0 ? ">" : " ", first);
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
        // ABS sempre; voltas + residual; REL só com referência válida (senão, o motivo).
        setLine(v, 0, tv, "ABS %s deg%s", pos, st);
        if (t.valid) {
          char tr[32];
          turnsText(t.pos, tr, sizeof tr);
          setLine(v, 1, tv, "    %s", tr);
        } else {
          setLine(v, 1, Style::Dim, "    -- rev");
        }
        int32_t rel;
        if (s.zeroValid && t.valid && absToRel(s.zeroAbs, t.pos, rel)) setLine(v, 2, tv, "REL %s deg", Cs(rel).b);
        else if (s.zeroValid) setLine(v, 2, Style::Dim, "REL --");
        else setLine(v, 2, strcmp(s.zeroReason, "boot") == 0 || strcmp(s.zeroReason, "cleared") == 0 ? Style::Dim : Style::Warn,
                     "REL n/a (zero: %s)", s.zeroReason);
        int32_t crel;
        if (relActive(s) && absToRel(s.zeroAbs, s.posTarget, crel)) setLine(v, 3, Style::Normal, "cmd REL %s deg", Cs(crel).b);
        else setLine(v, 3, Style::Normal, "cmd ABS %s deg", Cs(s.posTarget).b);
        if (t.valid) setLine(v, 4, tv, "err %s  I lim %s", Cs(s.posTarget - t.pos).b, Cs(s.limits.currentMax).b);
        else setLine(v, 4, Style::Dim, "err --  I lim %s", Cs(s.limits.currentMax).b);
        setLine(v, 5, Style::Warn, s.mode == MotorMode::Position ? "NO SPEED LIMIT IN POS MODE" : "NO SPEED LIMIT; mode not POS");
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
      case Screen::Limits: {
        setLine(v, 0, Style::Normal, "I lim %s mA", Cs(s.limits.currentMax).b);
        setLine(v, 1, Style::Normal, "POS min %s ABS", Cs(s.limits.posMin).b);
        setLine(v, 2, Style::Normal, "POS max %s ABS", Cs(s.limits.posMax).b);
        int32_t rlo, rhi;
        if (s.zeroValid && absToRel(s.zeroAbs, s.limits.posMin, rlo) && absToRel(s.zeroAbs, s.limits.posMax, rhi))
          setLine(v, 3, Style::Normal, "REL %s..%s", Cs(rlo).b, Cs(rhi).b);
        else
          setLine(v, 3, Style::Dim, "REL n/a (zero: %s)", s.zeroReason);
        if (s.zeroValid) setLine(v, 4, Style::Normal, "zero at ABS %s", Cs(s.zeroAbs).b);
        else setLine(v, 4, Style::Dim, "no zero");
        setLine(v, 5, s.output == Output::Off ? Style::Dim : Style::Warn,
                s.output == Output::Off ? "edit: MENU (output OFF)" : "locked: output not OFF");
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
    if (isMotion(screen_) || screen_ == Screen::Limits) hints(v, "< PREV", "MENU hold:OFF", "NEXT >");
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
