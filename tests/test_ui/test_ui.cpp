// Testes da interface local (Missão 002): rastreador de botões e modelo da UI integrados ao Controller
// real e ao motor simulado. O caminho de comando é o mesmo da firmware: texto -> parseLine -> execute.
#include <unity.h>

#include <string>
#include <vector>

#include "../test_core/fake_motor.h"
#include "cli_parser.h"
#include "controller.h"
#include "ui_input.h"
#include "ui_model.h"

using namespace rcl;
using namespace rcl::ui;

struct Capture : LineSink {
  std::vector<std::string> lines;
  void line(const char* s) override { lines.push_back(s); }
  bool has(const char* sub) const {
    for (auto& l : lines)
      if (l.find(sub) != std::string::npos) return true;
    return false;
  }
};

struct Rig {
  FakeMotor bus;
  Controller ctl;
  UiModel ui;
  Capture serial;
  std::vector<std::string> sent;  // comandos emitidos pela UI
  std::string lastResult;
  Rig() : ctl(bus) {
    ctl.boot(serial);
    tick();
  }
  const Snapshot& s() const { return ctl.snapshot(); }
  uint32_t now() const { return bus.t; }
  void tick() {
    ctl.poll(serial);
    ui.onTick(s(), now());
  }
  void submit(const Request& r) {
    if (!r.submit) return;
    sent.push_back(r.text);
    ParseResult pr = parseLine(r.text);
    pr.cmd.origin = 1;
    pr.cmd.expectRev = r.expectRev;
    Capture cap;
    ctl.execute(pr, cap);
    lastResult = cap.lines.empty() ? "" : cap.lines.back();
    ui.onResult(lastResult.rfind("OK", 0) == 0, lastResult.c_str(), now());
    ui.onTick(s(), now());
  }
  void ev(Btn b, EvType t = EvType::Click, uint8_t level = 0) { submit(ui.onEvent(Event{b, t, level}, s(), now())); }
  void click(Btn b, int n = 1) {
    for (int i = 0; i < n; ++i) ev(b);
  }
  std::string serialCmd(const char* text) {
    Capture cap;
    ctl.execute(parseLine(text), cap);
    ui.onTick(s(), now());
    return cap.lines.empty() ? "" : cap.lines.back();
  }
  View view() const {
    View v;
    ui.render(s(), now(), v);
    return v;
  }
  bool viewHas(const char* sub) const {
    View v = view();
    for (auto& l : v.lines)
      if (strstr(l.text, sub)) return true;
    return strstr(v.alert, sub) || strstr(v.title, sub);
  }
  void goTo(Screen target) {
    TEST_ASSERT_EQUAL((int)Mode::Nav, (int)ui.mode());
    for (int i = 0; i < 8 && ui.screen() != target; ++i) click(Btn::C);
  }
  // Menu: posiciona o cursor no item com o rótulo e seleciona.
  void menuSelect(const char* label) {
    TEST_ASSERT_EQUAL((int)Mode::Menu, (int)ui.mode());
    for (int i = 0; i < 10; ++i) {
      View v = view();
      for (auto& l : v.lines)
        if (l.style == Style::Cursor && strstr(l.text, label)) {
          click(Btn::B);
          return;
        }
      click(Btn::C);
    }
    TEST_FAIL_MESSAGE(label);
  }
  void confirmYes() {
    TEST_ASSERT_EQUAL((int)Mode::Confirm, (int)ui.mode());
    click(Btn::C);  // NO -> YES
    click(Btn::B);
  }
  void enableIn(Screen sc, MotorMode mode) {
    goTo(sc);
    if (s().mode != mode) {
      click(Btn::B);
      menuSelect("MODE");
      confirmYes();
    }
    click(Btn::B);
    menuSelect("ENABLE");
    confirmYes();
  }
};

void setUp() {}
void tearDown() {}

// ------------------------------------------------------------------ ButtonTracker

static int feed(ButtonTracker& bt, uint8_t raw, uint32_t from, uint32_t to, std::vector<Event>& out) {
  Event e[4];
  for (uint32_t t = from; t <= to; t += 10) {
    int n = bt.update(raw, t, e, 4);
    for (int i = 0; i < n; ++i) out.push_back(e[i]);
  }
  return (int)out.size();
}

void test_debounce_ignores_glitch_and_clicks_on_release() {
  ButtonTracker bt;
  std::vector<Event> ev;
  feed(bt, 0b001, 0, 10, ev);  // 20 ms de ruído (< 30 ms)
  feed(bt, 0, 20, 200, ev);
  TEST_ASSERT_EQUAL(0, (int)ev.size());
  feed(bt, 0b001, 210, 300, ev);  // pressionado ~90 ms
  TEST_ASSERT_EQUAL(0, (int)ev.size());
  feed(bt, 0, 310, 400, ev);
  TEST_ASSERT_EQUAL(1, (int)ev.size());
  TEST_ASSERT_EQUAL((int)Btn::A, (int)ev[0].btn);
  TEST_ASSERT_EQUAL((int)EvType::Click, (int)ev[0].type);
}

void test_repeat_accelerates_and_suppresses_click() {
  ButtonTracker bt;
  std::vector<Event> ev;
  feed(bt, 0b100, 0, 4000, ev);
  feed(bt, 0, 4010, 4200, ev);
  int l0 = 0, l1 = 0, l2 = 0, clicks = 0;
  for (auto& e : ev) {
    if (e.type == EvType::Click) clicks++;
    if (e.type == EvType::Repeat) (e.level == 0 ? l0 : (e.level == 1 ? l1 : l2))++;
  }
  TEST_ASSERT_EQUAL(0, clicks);
  TEST_ASSERT_TRUE(l0 > 0 && l1 > 0 && l2 > 0);
}

void test_long_hold_b_fires_once_without_click() {
  ButtonTracker bt;
  std::vector<Event> ev;
  feed(bt, 0b010, 0, 3000, ev);
  feed(bt, 0, 3010, 3200, ev);
  TEST_ASSERT_EQUAL(1, (int)ev.size());
  TEST_ASSERT_EQUAL((int)EvType::LongHold, (int)ev[0].type);
}

void test_chord_a_c_fires_once_and_suppresses_clicks() {
  ButtonTracker bt;
  std::vector<Event> ev;
  feed(bt, 0b001, 0, 60, ev);      // A
  feed(bt, 0b101, 70, 1500, ev);   // + C dentro da janela, mantidos 1,4 s
  feed(bt, 0b100, 1510, 1600, ev); // solta A
  feed(bt, 0, 1610, 1700, ev);     // solta C
  TEST_ASSERT_EQUAL(1, (int)ev.size());
  TEST_ASSERT_EQUAL((int)EvType::Chord, (int)ev[0].type);
  feed(bt, 0b001, 1710, 1800, ev);  // depois, A sozinho volta a funcionar
  feed(bt, 0, 1810, 1900, ev);
  TEST_ASSERT_EQUAL(2, (int)ev.size());
  TEST_ASSERT_EQUAL((int)EvType::Click, (int)ev[1].type);
}

void test_no_chord_after_repeat_started() {
  ButtonTracker bt;
  std::vector<Event> ev;
  feed(bt, 0b001, 0, 600, ev);  // A já repetindo
  feed(bt, 0b101, 610, 700, ev);
  for (auto& e : ev) TEST_ASSERT_NOT_EQUAL((int)EvType::Chord, (int)e.type);
}

// ------------------------------------------------------------------ navegação e segurança

void test_navigation_is_circular_and_sends_nothing() {
  Rig r;
  r.bus.clearLogs();
  TEST_ASSERT_EQUAL((int)Screen::Status, (int)r.ui.screen());
  r.click(Btn::A);
  TEST_ASSERT_EQUAL((int)Screen::Diag, (int)r.ui.screen());
  r.click(Btn::C);
  TEST_ASSERT_EQUAL((int)Screen::Status, (int)r.ui.screen());
  r.click(Btn::C, static_cast<int>(Screen::Count));  // volta inteira
  TEST_ASSERT_EQUAL((int)Screen::Status, (int)r.ui.screen());
  TEST_ASSERT_TRUE(r.sent.empty());
  TEST_ASSERT_TRUE(r.bus.writes.empty());
  TEST_ASSERT_FALSE(r.bus.sentCmd(kCmdEnable));
  TEST_ASSERT_EQUAL(1, r.bus.mode);  // navegar não muda o modo
}

void test_entering_screens_never_enables_or_changes_mode() {
  Rig r;
  r.bus.mode = 2;  // POSITION no motor
  r.tick();
  for (int i = 0; i < 6; ++i) {
    r.click(Btn::C);
    r.bus.t += 100;
    r.tick();
  }
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_EQUAL(2, r.bus.mode);
  TEST_ASSERT_TRUE(r.sent.empty());
}

void test_mode_change_requires_confirmation_default_no() {
  Rig r;
  r.goTo(Screen::Position);
  r.click(Btn::B);
  r.menuSelect("MODE");
  TEST_ASSERT_EQUAL((int)Mode::Confirm, (int)r.ui.mode());
  r.click(Btn::B);  // confirma o padrão: NO
  TEST_ASSERT_TRUE(r.sent.empty());
  TEST_ASSERT_EQUAL(1, r.bus.mode);
  r.click(Btn::B);
  r.menuSelect("MODE");
  r.confirmYes();
  TEST_ASSERT_EQUAL_STRING("MODE POSITION", r.sent.back().c_str());
  TEST_ASSERT_EQUAL(2, r.bus.mode);
  TEST_ASSERT_FALSE(r.bus.output);
}

void test_enable_requires_confirmation_and_matching_mode() {
  Rig r;
  r.goTo(Screen::Current);  // motor em SPEED
  r.click(Btn::B);
  r.menuSelect("ENABLE");
  TEST_ASSERT_TRUE(r.sent.empty());  // modo diferente: recusado localmente
  TEST_ASSERT_TRUE(r.viewHas("MODE first"));
  r.menuSelect("BACK");
  TEST_ASSERT_EQUAL((int)Mode::Nav, (int)r.ui.mode());
  r.goTo(Screen::Speed);
  r.click(Btn::B);
  r.menuSelect("ENABLE");
  r.click(Btn::B);  // NO
  TEST_ASSERT_FALSE(r.bus.output);
  r.click(Btn::B);
  r.menuSelect("ENABLE");
  r.confirmYes();
  TEST_ASSERT_TRUE(r.bus.output);
  TEST_ASSERT_EQUAL_INT32(0, r.bus.r(kPSpeed));  // ENABLE neutro do núcleo
}

void test_edit_values_not_sent_until_apply_and_cancel_discards() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.bus.clearLogs();
  r.sent.clear();
  r.click(Btn::B);
  r.menuSelect("SET");
  TEST_ASSERT_EQUAL((int)Mode::Edit, (int)r.ui.mode());
  r.click(Btn::C, 5);
  TEST_ASSERT_EQUAL_INT32(500, r.ui.editValue());  // 5 x 1 RPM
  TEST_ASSERT_TRUE(r.bus.writes.empty());
  r.click(Btn::B);  // menu de edição
  r.click(Btn::C, 2);  // CANCEL
  r.click(Btn::B);
  TEST_ASSERT_EQUAL((int)Mode::Nav, (int)r.ui.mode());
  TEST_ASSERT_TRUE(r.sent.empty());
  TEST_ASSERT_EQUAL_INT32(0, r.bus.r(kPSpeed));
}

void test_fine_step_then_increment_then_apply() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");  // passo inicial 1 RPM
  r.click(Btn::B);      // EditMenu (APPLY)
  r.click(Btn::C);      // STEP
  r.click(Btn::B);      // -> 10 RPM, volta a editar
  TEST_ASSERT_EQUAL((int)Mode::Edit, (int)r.ui.mode());
  r.click(Btn::B);
  r.click(Btn::C);
  r.click(Btn::B);      // -> 0.01 RPM
  r.click(Btn::C, 5);   // +0.05
  TEST_ASSERT_EQUAL_INT32(5, r.ui.editValue());
  r.click(Btn::B);      // EditMenu (APPLY)
  r.click(Btn::B);
  TEST_ASSERT_EQUAL_STRING("SPEED 0.05", r.sent.back().c_str());
  TEST_ASSERT_EQUAL_INT32(5, r.bus.r(kPSpeed));
}

void test_chord_cycles_step_and_stays_in_edit() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  TEST_ASSERT_TRUE(r.viewHas("step 1.00"));
  r.ev(Btn::A, EvType::Chord);
  TEST_ASSERT_EQUAL((int)Mode::Edit, (int)r.ui.mode());
  TEST_ASSERT_TRUE(r.viewHas("step 10.00"));
  r.ev(Btn::A, EvType::Chord);
  TEST_ASSERT_TRUE(r.viewHas("step 0.01"));
  r.click(Btn::C, 3);
  TEST_ASSERT_EQUAL_INT32(3, r.ui.editValue());  // 0,03 RPM: dois gestos + três cliques
  TEST_ASSERT_EQUAL_INT32(0, r.bus.r(kPSpeed));  // nada enviado ao motor durante a edição
}

void test_chord_ignored_outside_edit() {
  Rig r;
  r.ev(Btn::A, EvType::Chord);
  TEST_ASSERT_EQUAL((int)Screen::Status, (int)r.ui.screen());
  TEST_ASSERT_EQUAL((int)Mode::Nav, (int)r.ui.mode());
  TEST_ASSERT_TRUE(r.sent.empty());
}

void test_limits_clamp_edit_value() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  for (int i = 0; i < 50; ++i) r.ev(Btn::C, EvType::Repeat, 2);  // +100 RPM por disparo
  TEST_ASSERT_EQUAL_INT32(kDefaultLimits.speedMax, r.ui.editValue());
  for (int i = 0; i < 100; ++i) r.ev(Btn::A, EvType::Repeat, 2);
  TEST_ASSERT_EQUAL_INT32(-kDefaultLimits.speedMax, r.ui.editValue());
}

void test_apply_speed_reaches_motor_once() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.bus.clearLogs();
  r.click(Btn::B);
  r.menuSelect("SET");
  r.click(Btn::C, 12);  // 12 RPM
  r.click(Btn::B);      // EditMenu, cursor em APPLY
  r.click(Btn::B);
  TEST_ASSERT_EQUAL_STRING("SPEED 12.00", r.sent.back().c_str());
  TEST_ASSERT_EQUAL_INT32(1200, r.bus.r(kPSpeed));
  int speedWrites = 0;
  for (auto& w : r.bus.writes)
    if (w.first == kPSpeed) speedWrites++;
  TEST_ASSERT_EQUAL(1, speedWrites);
  TEST_ASSERT_TRUE(r.lastResult.rfind("OK", 0) == 0);
}

void test_position_and_current_edits_respect_window_and_limit() {
  Rig r;
  r.enableIn(Screen::Position, MotorMode::Position);
  TEST_ASSERT_TRUE(r.viewHas("NO SPEED LIMIT"));
  r.click(Btn::B);
  r.menuSelect("SET");
  for (int i = 0; i < 400; ++i) r.ev(Btn::C, EvType::Repeat, 2);
  TEST_ASSERT_EQUAL_INT32(kDefaultLimits.posMax, r.ui.editValue());
  r.click(Btn::B);
  r.click(Btn::C, 2);
  r.click(Btn::B);  // CANCEL
  r.serialCmd("DISABLE");
  r.enableIn(Screen::Current, MotorMode::Current);
  r.click(Btn::B);
  r.menuSelect("SET");
  for (int i = 0; i < 100; ++i) r.ev(Btn::C, EvType::Repeat, 2);
  TEST_ASSERT_EQUAL_INT32(kDefaultLimits.currentMax, r.ui.editValue());
}

void test_set_refused_when_disabled() {
  Rig r;
  r.goTo(Screen::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  TEST_ASSERT_EQUAL((int)Mode::Menu, (int)r.ui.mode());
  TEST_ASSERT_TRUE(r.viewHas("ENABLE first"));
}

// ------------------------------------------------------------------ DISABLE global

void test_long_hold_disables_from_any_state() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  r.click(Btn::C, 3);
  r.ev(Btn::B, EvType::LongHold);
  TEST_ASSERT_EQUAL_STRING("DISABLE", r.sent.back().c_str());
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_EQUAL((int)Mode::Nav, (int)r.ui.mode());
  TEST_ASSERT_EQUAL_INT32(0, r.bus.r(kPSpeed));  // o valor em edição nunca foi enviado
  // também na navegação pura e em telas sem menu
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.goTo(Screen::Diag);
  r.ev(Btn::B, EvType::LongHold);
  TEST_ASSERT_FALSE(r.bus.output);
}

void test_long_hold_request_is_urgent_and_unconditional() {
  Rig r;
  Request q = r.ui.onEvent(Event{Btn::B, EvType::LongHold, 0}, r.s(), r.now());
  TEST_ASSERT_TRUE(q.submit);
  TEST_ASSERT_TRUE(q.urgent);
  TEST_ASSERT_EQUAL_UINT32(0, q.expectRev);
}

void test_disable_unconfirmed_shows_cut_power() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.bus.down = true;
  r.ev(Btn::B, EvType::LongHold);
  TEST_ASSERT_TRUE(r.s().disableUnconfirmed);
  View v = r.view();
  TEST_ASSERT_EQUAL((int)OutBadge::Unconfirmed, (int)v.out);
  TEST_ASSERT_TRUE(strstr(v.alert, "CUT POWER") != nullptr);
}

// ------------------------------------------------------------------ CLI x interface local

void test_serial_change_reflected_in_view() {
  Rig r;
  r.goTo(Screen::Speed);
  r.serialCmd("ENABLE");
  r.serialCmd("SPEED 7.25");
  TEST_ASSERT_TRUE(r.viewHas("cmd  7.25 rpm"));
  TEST_ASSERT_EQUAL((int)OutBadge::On, (int)r.view().out);
}

void test_local_change_reflected_in_serial_status() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  r.click(Btn::C, 3);
  r.click(Btn::B);
  r.click(Btn::B);  // APPLY
  Capture cap;
  r.ctl.execute(parseLine("STATUS"), cap);
  TEST_ASSERT_TRUE(cap.has("speed.target_rpm=3.00"));
  TEST_ASSERT_TRUE(cap.has("output=ON"));
}

void test_serial_change_during_local_edit_makes_it_stale() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  r.click(Btn::C, 10);           // edição local: 10 RPM
  r.serialCmd("SPEED 2");        // operador na serial muda para 2 RPM
  TEST_ASSERT_TRUE(r.ui.editStale());
  r.click(Btn::B);               // EditMenu: RELOAD / CANCEL (sem APPLY)
  TEST_ASSERT_TRUE(r.viewHas("RELOAD"));
  TEST_ASSERT_FALSE(r.viewHas("APPLY"));
  r.click(Btn::B);               // RELOAD: recomeça do valor atual
  TEST_ASSERT_EQUAL_INT32(200, r.ui.editValue());
  TEST_ASSERT_EQUAL_INT32(200, r.bus.r(kPSpeed));  // a serial prevaleceu
}

void test_stale_request_rejected_by_controller() {
  // Corrida: a UI já montou o pedido com a revisão antiga, mas a serial entrou antes na fila.
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  r.click(Btn::C, 10);
  r.click(Btn::B);  // EditMenu
  Request q = r.ui.onEvent(Event{Btn::B, EvType::Click, 0}, r.s(), r.now());  // APPLY montado
  TEST_ASSERT_TRUE(q.submit);
  r.serialCmd("SPEED 2");  // processado antes do pedido local
  r.submit(q);
  TEST_ASSERT_TRUE(r.lastResult.rfind("ERR CONFLICT", 0) == 0);
  TEST_ASSERT_EQUAL_INT32(200, r.bus.r(kPSpeed));
}

void test_serial_disable_during_local_operation() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  r.click(Btn::C, 4);
  r.serialCmd("DISABLE");
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_TRUE(r.ui.editStale());
  r.click(Btn::B);
  TEST_ASSERT_FALSE(r.viewHas("APPLY"));
  TEST_ASSERT_EQUAL((int)OutBadge::Off, (int)r.view().out);
}

void test_local_disable_during_serial_operation() {
  Rig r;
  r.serialCmd("ENABLE");
  r.serialCmd("SPEED 20");
  TEST_ASSERT_TRUE(r.bus.output);
  r.ev(Btn::B, EvType::LongHold);
  TEST_ASSERT_FALSE(r.bus.output);
  Capture cap;
  r.ctl.execute(parseLine("STATUS"), cap);
  TEST_ASSERT_TRUE(cap.has("output=OFF"));
}

void test_confirm_cancelled_if_state_changes() {
  Rig r;
  r.goTo(Screen::Speed);
  r.click(Btn::B);
  r.menuSelect("ENABLE");
  TEST_ASSERT_EQUAL((int)Mode::Confirm, (int)r.ui.mode());
  r.serialCmd("MODE CURRENT");
  TEST_ASSERT_EQUAL((int)Mode::Nav, (int)r.ui.mode());
  TEST_ASSERT_FALSE(r.bus.output);
}

// ------------------------------------------------------------------ enlace e telemetria

void test_link_loss_cancels_edit_and_recovery_forces_off() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  r.bus.down = true;
  for (int i = 0; i < 6; ++i) {
    r.bus.t += 300;
    r.tick();
  }
  TEST_ASSERT_EQUAL((int)Mode::Nav, (int)r.ui.mode());
  TEST_ASSERT_TRUE(r.viewHas("CAN LINK LOST"));
  TEST_ASSERT_FALSE(r.view().linkOk);
  r.click(Btn::B);  // sem enlace, o menu não abre
  TEST_ASSERT_EQUAL((int)Mode::Nav, (int)r.ui.mode());
  r.bus.down = false;
  r.bus.output = true;
  r.bus.t += 2000;
  r.tick();
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_TRUE(r.view().linkOk);
}

void test_telemetry_stale_is_marked() {
  Rig r;
  r.bus.r(kPActSpeed) = 1234;
  r.bus.t += 300;
  r.tick();
  TEST_ASSERT_TRUE(r.viewHas("SPD 12.34 rpm"));
  View v = r.view();
  TEST_ASSERT_EQUAL((int)Style::Value, (int)v.lines[1].style);
  r.bus.t += 1500;  // sem nova aquisição
  v = r.view();
  TEST_ASSERT_EQUAL((int)Style::Dim, (int)v.lines[1].style);
  TEST_ASSERT_TRUE(strstr(v.lines[1].text, "stale") != nullptr);
}

void test_telemetry_does_not_bump_revision() {
  Rig r;
  uint32_t rev = r.s().rev;
  for (int i = 0; i < 10; ++i) {
    r.bus.r(kPActSpeed) = i * 100;
    r.bus.t += 250;
    r.tick();
  }
  TEST_ASSERT_EQUAL_UINT32(rev, r.s().rev);
}

void test_ui_does_not_query_can() {
  // Desenhar não gera tráfego: o modelo só lê o Snapshot.
  Rig r;
  uint32_t before = r.bus.framesTx;
  for (int sc = 0; sc < 6; ++sc) {
    r.click(Btn::C);
    for (int i = 0; i < 20; ++i) r.view();
  }
  TEST_ASSERT_EQUAL_UINT32(before, r.bus.framesTx);
}

// ------------------------------------------------------------------ conteúdo das telas

void test_status_legacy_fault_unknown() {
  FakeMotor m;
  m.legacy = true;
  Controller c(m);
  Capture cap;
  c.boot(cap);
  UiModel ui;
  View v;
  ui.render(c.snapshot(), m.t, v);
  bool found = false;
  for (auto& line : v.lines)
    if (strstr(line.text, "unknown(fw<V3)")) found = true;
  TEST_ASSERT_TRUE(found);
}

void test_legacy_fault_from_command_reply_is_qualified() {
  FakeMotor m;
  m.legacy = true;
  Controller c(m);
  Capture cap;
  c.boot(cap);
  c.execute(parseLine("MODE SPEED"), cap);  // a escrita devolve quadro de status: bits "conhecidos"
  UiModel ui;
  View v;
  ui.render(c.snapshot(), m.t, v);
  bool found = false;
  for (auto& line : v.lines)
    if (strstr(line.text, "FAULT none (last cmd)")) found = true;
  TEST_ASSERT_TRUE(found);
}

void test_encoder_screen_counts_only_in_encoder_mode_and_no_angle() {
  Rig r;
  r.goTo(Screen::Encoder);
  TEST_ASSERT_TRUE(r.viewHas("detents --"));
  TEST_ASSERT_TRUE(r.viewHas("not validated"));
  r.serialCmd("MODE ENCODER");
  r.bus.r(kPEncoder) = -75;
  r.bus.t += 300;
  r.tick();
  TEST_ASSERT_TRUE(r.viewHas("detents -75"));
  TEST_ASSERT_TRUE(r.viewHas("HAPTIC OFF"));
  r.serialCmd("ENABLE");
  TEST_ASSERT_TRUE(r.viewHas("HAPTIC ON"));
}

void test_diag_screen_shows_counters_and_versions() {
  Rig r;
  r.ui.setFirmware("0.3.0");
  r.goTo(Screen::Diag);
  r.bus.t += 300;
  r.tick();
  TEST_ASSERT_TRUE(r.viewHas("1000000 bps"));
  TEST_ASSERT_TRUE(r.viewHas("PLC 0.3.0"));
  TEST_ASSERT_TRUE(r.viewHas("RC fw V3+"));
}

void test_leftover_motor_targets_are_shown_not_assumed_zero() {
  FakeMotor m;
  m.r(kPSpeed) = 500;  // 5 RPM deixados por uma sessão anterior
  Controller c(m);
  Capture cap;
  c.boot(cap);
  TEST_ASSERT_EQUAL_INT32(500, c.snapshot().speedTarget);
  // e ENABLE continua neutralizando: nenhum movimento herdado
  c.execute(parseLine("ENABLE"), cap);
  TEST_ASSERT_EQUAL_INT32(0, m.r(kPSpeed));
  TEST_ASSERT_EQUAL_INT32(0, c.snapshot().speedTarget);
}

void test_output_badge_always_present_during_edit() {
  Rig r;
  r.enableIn(Screen::Speed, MotorMode::Speed);
  r.click(Btn::B);
  r.menuSelect("SET");
  TEST_ASSERT_EQUAL((int)OutBadge::On, (int)r.view().out);
  TEST_ASSERT_EQUAL((int)Mode::Edit, (int)r.view().mode);
}

// ------------------------------------------------------------------ Missão 002A: zero, REL/ABS e limites

static std::string lineWith(const View& v, const char* sub) {
  for (auto& l : v.lines)
    if (strstr(l.text, sub)) return l.text;
  return "";
}

void test_position_screen_abs_turns_and_rel_unavailable() {
  Rig r;
  r.bus.r(kPActPosition) = 38764300;  // 387643 graus
  r.bus.t += 300;
  r.tick();
  r.goTo(Screen::Position);
  View v = r.view();
  TEST_ASSERT_TRUE(r.viewHas("ABS 387643.00 deg"));
  TEST_ASSERT_TRUE(r.viewHas("1076 rev + 283.00"));
  TEST_ASSERT_TRUE(r.viewHas("REL n/a (zero: boot)"));
  TEST_ASSERT_TRUE(r.viewHas("cmd ABS"));
}

void test_zero_from_display_needs_confirmation_and_output_off() {
  Rig r;
  r.bus.r(kPActPosition) = 12345;
  r.bus.t += 300;
  r.tick();
  r.goTo(Screen::Position);
  r.click(Btn::B);
  r.menuSelect("ZERO");
  TEST_ASSERT_EQUAL((int)Mode::Confirm, (int)r.ui.mode());
  r.click(Btn::B);  // NO (padrão)
  TEST_ASSERT_FALSE(r.s().zeroValid);
  r.click(Btn::B);
  r.menuSelect("ZERO");
  r.confirmYes();
  TEST_ASSERT_EQUAL_STRING("ZERO", r.sent.back().c_str());
  TEST_ASSERT_TRUE(r.s().zeroValid);
  TEST_ASSERT_EQUAL_INT32(12345, r.s().zeroAbs);
  r.bus.t += 300;
  r.tick();
  TEST_ASSERT_TRUE(r.viewHas("REL 0.00 deg"));
  // com a saída ON, ZERO e ZERO CLEAR ficam indisponíveis
  r.serialCmd("MODE POSITION");
  r.serialCmd("ENABLE");
  r.click(Btn::B);
  size_t before = r.sent.size();
  r.menuSelect("ZERO CLEAR");
  TEST_ASSERT_EQUAL((int)before, (int)r.sent.size());
  TEST_ASSERT_TRUE(r.viewHas("needs output OFF"));
  TEST_ASSERT_TRUE(r.s().zeroValid);
}

void test_rel_edit_is_default_with_zero_and_abs_is_explicit() {
  Rig r;
  r.bus.r(kPActPosition) = 500000;  // 5000 graus
  r.bus.t += 300;
  r.tick();
  r.serialCmd("ZERO");
  r.serialCmd("LIMIT CENTER 90");
  r.enableIn(Screen::Position, MotorMode::Position);
  TEST_ASSERT_TRUE(r.s().output == Output::On);
  r.click(Btn::B);
  r.menuSelect("SET REL");
  TEST_ASSERT_EQUAL((int)UiModel::Target::PosRel, (int)r.ui.target());
  TEST_ASSERT_EQUAL_INT32(0, r.ui.editValue());
  r.click(Btn::C, 10);  // +10 graus REL
  r.click(Btn::B);
  r.click(Btn::B);      // APPLY
  TEST_ASSERT_EQUAL_STRING("RPOS 10.00", r.sent.back().c_str());
  TEST_ASSERT_EQUAL_INT32(501000, r.bus.r(kPPosition));
  // opção explícita: USE ABS
  r.click(Btn::B);
  r.menuSelect("USE ABS");
  TEST_ASSERT_FALSE(r.ui.coordRel());
  TEST_ASSERT_EQUAL((int)Mode::Menu, (int)r.ui.mode());  // o menu continua aberto após alternar
  r.menuSelect("SET ABS");
  TEST_ASSERT_EQUAL((int)UiModel::Target::PosAbs, (int)r.ui.target());
  TEST_ASSERT_EQUAL_INT32(501000, r.ui.editValue());
  r.click(Btn::A, 5);
  r.click(Btn::B);
  r.click(Btn::B);
  TEST_ASSERT_EQUAL_STRING("POSITION 5005.00", r.sent.back().c_str());
}

void test_rel_edit_unavailable_without_zero() {
  Rig r;
  r.enableIn(Screen::Position, MotorMode::Position);
  r.click(Btn::B);
  r.menuSelect("SET ABS");  // sem zero, só ABS
  TEST_ASSERT_EQUAL((int)UiModel::Target::PosAbs, (int)r.ui.target());
  r.click(Btn::B);
  r.click(Btn::C, 2);
  r.click(Btn::B);  // CANCEL
  r.click(Btn::B);
  r.menuSelect("USE REL");
  TEST_ASSERT_TRUE(r.viewHas("no ZERO: absolute only"));
}

void test_limits_screen_edit_needs_output_off_and_confirmation() {
  Rig r;
  r.goTo(Screen::Limits);
  TEST_ASSERT_TRUE(r.viewHas("I lim 300.00 mA"));
  r.click(Btn::B);
  r.menuSelect("SET I LIM");
  r.ev(Btn::A, EvType::Chord);  // passo 1 -> 10 mA (A+C também funciona aqui)
  r.click(Btn::A, 10);          // 300 - 100 = 200 mA
  TEST_ASSERT_EQUAL_INT32(20000, r.ui.editValue());
  r.click(Btn::B);
  r.click(Btn::B);  // APPLY -> confirmação
  TEST_ASSERT_EQUAL((int)Mode::Confirm, (int)r.ui.mode());
  TEST_ASSERT_TRUE(r.viewHas("LIMIT CURRENT 200.00"));
  r.click(Btn::B);  // NO
  TEST_ASSERT_EQUAL_INT32(30000, r.s().limits.currentMax);
  r.click(Btn::B);
  r.menuSelect("SET I LIM");
  r.click(Btn::A, 100);
  r.click(Btn::B);
  r.click(Btn::B);
  r.confirmYes();
  TEST_ASSERT_EQUAL_INT32(20000, r.s().limits.currentMax);  // 300 - 100 x 1 mA
  TEST_ASSERT_TRUE(r.lastResult.rfind("OK", 0) == 0);
  // saída ON: bloqueado
  r.serialCmd("ENABLE");
  r.click(Btn::B);
  size_t before = r.sent.size();
  r.menuSelect("SET POS MIN");
  TEST_ASSERT_EQUAL((int)before, (int)r.sent.size());
  TEST_ASSERT_EQUAL((int)Mode::Menu, (int)r.ui.mode());
  TEST_ASSERT_TRUE(r.viewHas("LIMITS need output OFF"));
}

void test_center_limits_from_display() {
  Rig r;
  r.bus.r(kPActPosition) = 1000000;
  r.bus.t += 300;
  r.tick();
  r.goTo(Screen::Limits);
  r.click(Btn::B);
  r.menuSelect("CENTER");
  TEST_ASSERT_TRUE(r.viewHas("CENTER needs a valid ZERO"));
  r.menuSelect("BACK");
  r.serialCmd("ZERO");
  r.click(Btn::B);
  r.menuSelect("CENTER");
  TEST_ASSERT_EQUAL((int)UiModel::Target::CenterHalf, (int)r.ui.target());
  TEST_ASSERT_EQUAL_INT32(0, r.ui.editValue());  // largura explícita
  r.click(Btn::B);
  r.click(Btn::B);  // APPLY com 0: recusado localmente, continua no menu de edição
  TEST_ASSERT_TRUE(r.viewHas("half width > 0"));
  TEST_ASSERT_EQUAL((int)Mode::EditMenu, (int)r.ui.mode());
  r.click(Btn::C);  // cursor -> STEP
  r.click(Btn::B);  // STEP: passo 1 -> 10 graus e volta a editar
  TEST_ASSERT_EQUAL((int)Mode::Edit, (int)r.ui.mode());
  r.click(Btn::C, 9);  // 90 graus
  TEST_ASSERT_EQUAL_INT32(9000, r.ui.editValue());
  r.click(Btn::B);
  r.click(Btn::B);  // APPLY -> confirmação com os limites resultantes
  TEST_ASSERT_TRUE(r.viewHas("LIMIT CENTER 90.00"));
  TEST_ASSERT_TRUE(r.viewHas("abs 9910.00..10090.00"));
  TEST_ASSERT_TRUE(r.viewHas("rel -90.00..90.00"));
  r.confirmYes();
  TEST_ASSERT_EQUAL_INT32(991000, r.s().limits.posMin);
  TEST_ASSERT_EQUAL_INT32(1009000, r.s().limits.posMax);
}

void test_new_zero_keeps_absolute_limits_in_display() {
  Rig r;
  r.bus.r(kPActPosition) = 0;
  r.bus.t += 300;
  r.tick();
  r.serialCmd("ZERO");
  r.serialCmd("LIMIT CENTER 45");
  r.bus.r(kPActPosition) = 2000;
  r.serialCmd("ZERO");
  r.goTo(Screen::Limits);
  TEST_ASSERT_TRUE(r.viewHas("POS min -45.00 ABS"));
  TEST_ASSERT_TRUE(r.viewHas("POS max 45.00 ABS"));
  TEST_ASSERT_TRUE(r.viewHas("REL -65.00..25.00"));
}

void test_limit_edit_started_before_zero_change_is_stale() {
  Rig r;
  r.serialCmd("ZERO");
  r.goTo(Screen::Limits);
  r.click(Btn::B);
  r.menuSelect("SET POS MIN REL");
  r.click(Btn::C, 3);
  r.bus.r(kPActPosition) = 50000;
  r.serialCmd("ZERO");  // referência alterada pela serial
  TEST_ASSERT_TRUE(r.ui.editStale());
  r.click(Btn::B);
  TEST_ASSERT_FALSE(r.viewHas("APPLY"));
  // corrida: pedido montado antes da troca de referência -> ERR CONFLICT
  r.click(Btn::B);  // RELOAD (zero ainda válido)
  r.click(Btn::C);
  r.click(Btn::B);   // EditMenu
  r.click(Btn::B);   // APPLY -> confirmação (presa à revisão da edição)
  TEST_ASSERT_EQUAL((int)Mode::Confirm, (int)r.ui.mode());
  r.click(Btn::C);
  Request q = r.ui.onEvent(Event{Btn::B, EvType::Click, 0}, r.s(), r.now());
  TEST_ASSERT_TRUE(q.submit);
  r.serialCmd("ZERO CLEAR");
  r.submit(q);
  TEST_ASSERT_TRUE(r.lastResult.rfind("ERR CONFLICT", 0) == 0);
}

void test_rel_edit_cancelled_when_zero_invalidated() {
  Rig r;
  r.serialCmd("ZERO");
  r.serialCmd("LIMIT CENTER 90");
  r.enableIn(Screen::Position, MotorMode::Position);
  r.click(Btn::B);
  r.menuSelect("SET REL");
  r.click(Btn::C, 4);
  r.bus.down = true;
  for (int i = 0; i < 6; ++i) {
    r.bus.t += 300;
    r.tick();
  }
  TEST_ASSERT_EQUAL((int)Mode::Nav, (int)r.ui.mode());
  TEST_ASSERT_FALSE(r.s().zeroValid);
  r.bus.down = false;
  r.bus.t += 2000;
  r.tick();
  TEST_ASSERT_TRUE(r.viewHas("REL n/a (zero: link lost)"));
  View v = r.view();
  TEST_ASSERT_EQUAL((int)Style::Warn, (int)v.lines[2].style);
  TEST_ASSERT_FALSE(r.s().zeroValid);  // não restaurado
}

void test_enable_refused_outside_window_from_display() {
  Rig r;
  r.bus.mode = 2;
  r.bus.r(kPActPosition) = 500000;  // fora de +-3600
  r.bus.t += 300;
  r.tick();
  r.goTo(Screen::Position);
  r.click(Btn::B);
  r.menuSelect("ENABLE");
  r.confirmYes();
  TEST_ASSERT_TRUE(r.lastResult.rfind("ERR RANGE", 0) == 0);
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_TRUE(r.viewHas("ERR RANGE"));
}

void test_long_menu_scrolls_and_disable_still_works() {
  Rig r;
  r.serialCmd("MODE POSITION");
  r.serialCmd("ENABLE");
  r.goTo(Screen::Position);
  r.click(Btn::B);
  r.click(Btn::C, 7);  // último item (BACK)
  TEST_ASSERT_TRUE(r.viewHas("> BACK"));
  TEST_ASSERT_TRUE(r.viewHas("item 8/8"));
  r.ev(Btn::B, EvType::LongHold);
  TEST_ASSERT_FALSE(r.bus.output);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_debounce_ignores_glitch_and_clicks_on_release);
  RUN_TEST(test_repeat_accelerates_and_suppresses_click);
  RUN_TEST(test_long_hold_b_fires_once_without_click);
  RUN_TEST(test_chord_a_c_fires_once_and_suppresses_clicks);
  RUN_TEST(test_no_chord_after_repeat_started);
  RUN_TEST(test_chord_cycles_step_and_stays_in_edit);
  RUN_TEST(test_chord_ignored_outside_edit);
  RUN_TEST(test_navigation_is_circular_and_sends_nothing);
  RUN_TEST(test_entering_screens_never_enables_or_changes_mode);
  RUN_TEST(test_mode_change_requires_confirmation_default_no);
  RUN_TEST(test_enable_requires_confirmation_and_matching_mode);
  RUN_TEST(test_edit_values_not_sent_until_apply_and_cancel_discards);
  RUN_TEST(test_fine_step_then_increment_then_apply);
  RUN_TEST(test_limits_clamp_edit_value);
  RUN_TEST(test_apply_speed_reaches_motor_once);
  RUN_TEST(test_position_and_current_edits_respect_window_and_limit);
  RUN_TEST(test_set_refused_when_disabled);
  RUN_TEST(test_long_hold_disables_from_any_state);
  RUN_TEST(test_long_hold_request_is_urgent_and_unconditional);
  RUN_TEST(test_disable_unconfirmed_shows_cut_power);
  RUN_TEST(test_serial_change_reflected_in_view);
  RUN_TEST(test_local_change_reflected_in_serial_status);
  RUN_TEST(test_serial_change_during_local_edit_makes_it_stale);
  RUN_TEST(test_stale_request_rejected_by_controller);
  RUN_TEST(test_serial_disable_during_local_operation);
  RUN_TEST(test_local_disable_during_serial_operation);
  RUN_TEST(test_confirm_cancelled_if_state_changes);
  RUN_TEST(test_link_loss_cancels_edit_and_recovery_forces_off);
  RUN_TEST(test_telemetry_stale_is_marked);
  RUN_TEST(test_telemetry_does_not_bump_revision);
  RUN_TEST(test_ui_does_not_query_can);
  RUN_TEST(test_status_legacy_fault_unknown);
  RUN_TEST(test_legacy_fault_from_command_reply_is_qualified);
  RUN_TEST(test_encoder_screen_counts_only_in_encoder_mode_and_no_angle);
  RUN_TEST(test_diag_screen_shows_counters_and_versions);
  RUN_TEST(test_leftover_motor_targets_are_shown_not_assumed_zero);
  RUN_TEST(test_output_badge_always_present_during_edit);
  RUN_TEST(test_position_screen_abs_turns_and_rel_unavailable);
  RUN_TEST(test_zero_from_display_needs_confirmation_and_output_off);
  RUN_TEST(test_rel_edit_is_default_with_zero_and_abs_is_explicit);
  RUN_TEST(test_rel_edit_unavailable_without_zero);
  RUN_TEST(test_limits_screen_edit_needs_output_off_and_confirmation);
  RUN_TEST(test_center_limits_from_display);
  RUN_TEST(test_new_zero_keeps_absolute_limits_in_display);
  RUN_TEST(test_limit_edit_started_before_zero_change_is_stale);
  RUN_TEST(test_rel_edit_cancelled_when_zero_invalidated);
  RUN_TEST(test_enable_refused_outside_window_from_display);
  RUN_TEST(test_long_menu_scrolls_and_disable_still_works);
  return UNITY_END();
}
