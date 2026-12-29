// Testes de unidade no host (pio test -e native). Cobrem: unidades, parser da CLI, codec do protocolo,
// validação de parâmetros, transições de estado e tratamento de erros do Controller.
#include <unity.h>

#include <string>
#include <vector>

#include "cli_parser.h"
#include "controller.h"
#include "fake_motor.h"
#include "safety_limits.h"
#include "protocol.h"
#include "units.h"

using namespace rcl;
using namespace rcl::proto;

struct Capture : LineSink {
  std::vector<std::string> lines;
  void line(const char* s) override { lines.push_back(s); }
  std::string last() const { return lines.empty() ? "" : lines.back(); }
  bool has(const char* sub) const {
    for (auto& l : lines)
      if (l.find(sub) != std::string::npos) return true;
    return false;
  }
  void clear() { lines.clear(); }
};

static std::string run(Controller& c, const char* cmd, Capture& cap) {
  cap.clear();
  c.execute(parseLine(cmd), cap);
  return cap.last();
}

static bool startsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

void setUp() {}
void tearDown() {}

// ------------------------------------------------------------------ unidades

void test_parse_centi_valid() {
  int32_t v;
  TEST_ASSERT_TRUE(parseCenti("12", v));    TEST_ASSERT_EQUAL_INT32(1200, v);
  TEST_ASSERT_TRUE(parseCenti("12.5", v));  TEST_ASSERT_EQUAL_INT32(1250, v);
  TEST_ASSERT_TRUE(parseCenti("-0.01", v)); TEST_ASSERT_EQUAL_INT32(-1, v);
  TEST_ASSERT_TRUE(parseCenti("+3.07", v)); TEST_ASSERT_EQUAL_INT32(307, v);
  TEST_ASSERT_TRUE(parseCenti(".5", v));    TEST_ASSERT_EQUAL_INT32(50, v);
  TEST_ASSERT_TRUE(parseCenti("0", v));     TEST_ASSERT_EQUAL_INT32(0, v);
  TEST_ASSERT_TRUE(parseCenti("21000000", v)); TEST_ASSERT_EQUAL_INT32(2100000000, v);
}

void test_parse_centi_invalid() {
  int32_t v;
  const char* bad[] = {"", "-", ".", "1.234", "1e3", "abc", "1,5", "12abc", "--1", "21000000.01", "99999999999", " 1"};
  for (const char* b : bad) TEST_ASSERT_FALSE_MESSAGE(parseCenti(b, v), b);
  TEST_ASSERT_FALSE(parseCenti(nullptr, v));
}

void test_parse_int_uint() {
  int32_t i;
  uint32_t u;
  TEST_ASSERT_TRUE(parseInt32("-2147483648", i)); TEST_ASSERT_EQUAL_INT32(INT32_MIN, i);
  TEST_ASSERT_FALSE(parseInt32("2147483648", i));
  TEST_ASSERT_FALSE(parseInt32("1.5", i));
  TEST_ASSERT_TRUE(parseUint("168", u));  TEST_ASSERT_EQUAL_UINT32(168, u);
  TEST_ASSERT_TRUE(parseUint("0xA8", u)); TEST_ASSERT_EQUAL_UINT32(0xA8, u);
  TEST_ASSERT_TRUE(parseUint("0xa8", u)); TEST_ASSERT_EQUAL_UINT32(0xA8, u);
  TEST_ASSERT_FALSE(parseUint("0x", u));
  TEST_ASSERT_FALSE(parseUint("-1", u));
  TEST_ASSERT_FALSE(parseUint("12a", u));
  TEST_ASSERT_FALSE(parseUint("4294967296", u));
}

void test_format_centi() {
  char b[16];
  formatCenti(b, sizeof b, 1250);  TEST_ASSERT_EQUAL_STRING("12.50", b);
  formatCenti(b, sizeof b, -1);    TEST_ASSERT_EQUAL_STRING("-0.01", b);
  formatCenti(b, sizeof b, 0);     TEST_ASSERT_EQUAL_STRING("0.00", b);
  formatCenti(b, sizeof b, -2100000000); TEST_ASSERT_EQUAL_STRING("-21000000.00", b);
}

void test_roundtrip_centi() {
  const int32_t samples[] = {0, 1, -1, 99, 100, -12345, 2100000000, -2100000000};
  for (int32_t s : samples) {
    char b[24];
    int32_t back;
    formatCenti(b, sizeof b, s);
    TEST_ASSERT_TRUE_MESSAGE(parseCenti(b, back), b);
    TEST_ASSERT_EQUAL_INT32(s, back);
  }
}

void test_turns_residual() {
  int32_t t, r;
  turnsResidual(0, t, r);       TEST_ASSERT_EQUAL_INT32(0, t);  TEST_ASSERT_EQUAL_INT32(0, r);
  turnsResidual(43010, t, r);   TEST_ASSERT_EQUAL_INT32(1, t);  TEST_ASSERT_EQUAL_INT32(7010, r);
  turnsResidual(36000, t, r);   TEST_ASSERT_EQUAL_INT32(1, t);  TEST_ASSERT_EQUAL_INT32(0, r);
  turnsResidual(-54000, t, r);  TEST_ASSERT_EQUAL_INT32(-2, t); TEST_ASSERT_EQUAL_INT32(18000, r);
  turnsResidual(-1, t, r);      TEST_ASSERT_EQUAL_INT32(-1, t); TEST_ASSERT_EQUAL_INT32(35999, r);
  turnsResidual(-36000, t, r);  TEST_ASSERT_EQUAL_INT32(-1, t); TEST_ASSERT_EQUAL_INT32(0, r);
  turnsResidual(38764300, t, r); TEST_ASSERT_EQUAL_INT32(1076, t); TEST_ASSERT_EQUAL_INT32(28300, r);
  turnsResidual(INT32_MIN, t, r); TEST_ASSERT_TRUE(r >= 0 && r < 36000);  // sem overflow
  TEST_ASSERT_EQUAL_INT64((int64_t)INT32_MIN, (int64_t)t * 36000 + r);
  turnsResidual(INT32_MAX, t, r);
  TEST_ASSERT_EQUAL_INT64((int64_t)INT32_MAX, (int64_t)t * 36000 + r);
}

void test_abs_rel_conversions_and_overflow() {
  int32_t v;
  TEST_ASSERT_TRUE(relToAbs(38764300, -100, v)); TEST_ASSERT_EQUAL_INT32(38764200, v);
  TEST_ASSERT_TRUE(absToRel(38764300, 38764200, v)); TEST_ASSERT_EQUAL_INT32(-100, v);
  TEST_ASSERT_TRUE(relToAbs(-500, -500, v)); TEST_ASSERT_EQUAL_INT32(-1000, v);
  TEST_ASSERT_TRUE(relToAbs(0, kCentiMax, v));
  TEST_ASSERT_FALSE(relToAbs(1, kCentiMax, v));                 // passa de +2,1e9
  TEST_ASSERT_FALSE(relToAbs(-kCentiMax, -1, v));
  TEST_ASSERT_FALSE(absToRel(-kCentiMax, kCentiMax, v));        // diferença de 4,2e9
  TEST_ASSERT_TRUE(absToRel(kCentiMax, kCentiMax, v)); TEST_ASSERT_EQUAL_INT32(0, v);
}

// ------------------------------------------------------------------ protocolo (exemplos do PDF do fabricante)

static void expectFrame(const Frame& f, uint32_t id, const uint8_t (&d)[8]) {
  TEST_ASSERT_EQUAL_HEX32(id, f.id);
  TEST_ASSERT_EQUAL_UINT8(8, f.len);
  TEST_ASSERT_EQUAL_HEX8_ARRAY(d, f.data, 8);
}

void test_encode_manufacturer_examples() {
  // "Set Motor Speed to 3000 rpm   120000A8   0A 70 00 00 E0 93 04 00"  (3000 rpm x100 = 300000)
  expectFrame(makeWrite(0xA8, 0x700A, 300000), 0x120000A8, {0x0A, 0x70, 0, 0, 0xE0, 0x93, 0x04, 0});
  // "Set Motor Speed to -3000 rpm  ... 20 6C FB FF"
  expectFrame(makeWrite(0xA8, 0x700A, -300000), 0x120000A8, {0x0A, 0x70, 0, 0, 0x20, 0x6C, 0xFB, 0xFF});
  // "Set Motor Position to 20000   16 70 00 00 80 84 1E 00"
  expectFrame(makeWrite(0xA8, 0x7016, 2000000), 0x120000A8, {0x16, 0x70, 0, 0, 0x80, 0x84, 0x1E, 0});
  // "Set Motor to Speed Mode       05 70 00 00 01 00 00 00"
  expectFrame(makeWrite(0xA8, 0x7005, 1), 0x120000A8, {0x05, 0x70, 0, 0, 0x01, 0, 0, 0});
  // "Read Motor Speed              110000A8   0A 70 00 00 00 00 00 00"
  expectFrame(makeRead(0xA8, 0x700A), 0x110000A8, {0x0A, 0x70, 0, 0, 0, 0, 0, 0});
  // "Motor Enable 030000A8 / Motor Stop 040000A8 / Release stall 090000A8 / device ID 000000A8"
  expectFrame(makeSimple(kCmdEnable, 0xA8), 0x030000A8, {0});
  expectFrame(makeSimple(kCmdDisable, 0xA8), 0x040000A8, {0});
  expectFrame(makeSimple(kCmdClearStall, 0xA8), 0x090000A8, {0});
  expectFrame(makeSimple(kCmdDiscover, 0xA8), 0x000000A8, {0});
  // Exemplo do protocolo V3: host 0x05 -> motor 0x64 consulta de status = 0x02000564 (host fixo 0 aqui)
  TEST_ASSERT_EQUAL_HEX32(0x02000064, makeSimple(kCmdStatus, 0x64).id);
}

void test_decode_status_frame() {
  Frame f = {};
  f.len = 8;
  // estado=1 (execução), modo=2 (posição), falha=0b010 (travamento), motor A8, host 00
  f.id = (2u << 24) | (1u << 22) | (2u << 19) | (2u << 16) | (0xA8u << 8) | 0x00;
  f.data[0] = 0x2C; f.data[1] = 0x01;  // 300 rpm
  f.data[2] = 0x9C; f.data[3] = 0xFF;  // -100 graus
  f.data[4] = 0x64; f.data[5] = 0x00;  // 100 mA
  f.data[6] = 0x0C; f.data[7] = 0x00;  // 12 V
  StatusInfo s;
  TEST_ASSERT_TRUE(decodeStatus(f, s));
  TEST_ASSERT_EQUAL_UINT8(1, s.state);
  TEST_ASSERT_EQUAL_UINT8(2, s.mode);
  TEST_ASSERT_EQUAL_UINT8(2, s.fault);
  TEST_ASSERT_EQUAL_UINT8(0xA8, s.motorId);
  TEST_ASSERT_EQUAL_INT16(300, s.speedRpm);
  TEST_ASSERT_EQUAL_INT16(-100, s.posDeg);
  TEST_ASSERT_EQUAL_INT16(100, s.currentMa);
  TEST_ASSERT_EQUAL_INT16(12, s.vinV);
  TEST_ASSERT_TRUE(matches(Match{Expect::Status, 0xA8, 0}, f));
  TEST_ASSERT_FALSE(matches(Match{Expect::Status, 0xA9, 0}, f));
}

void test_decode_param_reply_and_matching() {
  Frame f = {};
  f.len = 8;
  f.id = (0x11u << 24) | (0u << 8) | 0xA8;
  f.data[0] = 0x30; f.data[1] = 0x70;
  f.data[4] = 0x20; f.data[5] = 0x6C; f.data[6] = 0xFB; f.data[7] = 0xFF;  // -300000
  uint16_t idx; int32_t v; uint8_t h, m;
  TEST_ASSERT_TRUE(decodeParamReply(f, idx, v, h, m));
  TEST_ASSERT_EQUAL_HEX16(0x7030, idx);
  TEST_ASSERT_EQUAL_INT32(-300000, v);
  TEST_ASSERT_TRUE(matches(Match{Expect::Param, 0xA8, 0x7030}, f));
  TEST_ASSERT_FALSE(matches(Match{Expect::Param, 0xA8, 0x7031}, f));  // índice diferente
  f.data[2] = 1;  // bytes reservados devem ser zero
  TEST_ASSERT_FALSE(decodeParamReply(f, idx, v, h, m));
}

void test_discovery_reply_matching() {
  Frame f = {};
  f.len = 8;
  f.id = (0xA8u << 8) | 0xFE;
  TEST_ASSERT_TRUE(matches(Match{Expect::Discovery, 0xA8, 0}, f));
  TEST_ASSERT_FALSE(matches(Match{Expect::Discovery, 0x64, 0}, f));
  f.id |= (1u << 16);
  TEST_ASSERT_FALSE(matches(Match{Expect::Discovery, 0xA8, 0}, f));
}

void test_write_allow_list() {
  TEST_ASSERT_TRUE(isWriteAllowed(kPSpeed));
  TEST_ASSERT_TRUE(isWriteAllowed(kPMode));
  TEST_ASSERT_FALSE(isWriteAllowed(0x7002));  // salvar flash
  TEST_ASSERT_FALSE(isWriteAllowed(0x7003));
  TEST_ASSERT_FALSE(isWriteAllowed(kPOutput));
  TEST_ASSERT_FALSE(isWriteAllowed(0x7065));  // CAN ID
  TEST_ASSERT_FALSE(isWriteAllowed(0x7070));  // calibração
  TEST_ASSERT_FALSE(isWriteAllowed(kPSpeedKp));
  FakeMotor bus;
  RollerDriver d(bus);
  TEST_ASSERT_EQUAL((int)DErr::NotAllowed, (int)d.writeVerified(0x7002, 1));
  TEST_ASSERT_EQUAL(0, (int)bus.framesTx);  // nada foi enviado
}

// ------------------------------------------------------------------ parser

void test_parser_required_commands() {
  const char* ok[] = {"HELP", "INFO", "STATUS", "MODE SPEED", "MODE POSITION", "MODE CURRENT", "MODE ENCODER",
                      "SPEED 10", "POSITION 90", "CURRENT 100", "ENABLE", "DISABLE", "MONITOR", "MONITOR 100",
                      "MONITOR OFF", "ENCODER", "ENCODER SET 0", "LIMIT", "LIMIT CURRENT 200", "PID", "PID SPEED",
                      "ERRORS", "CLEAR", "CAN", "BITRATE", "BITRATE 500000", "BITRATE SCAN", "PING", "TARGET 0xA8",
                      "WATCHDOG 2000", "WATCHDOG OFF", "TRACE", "TRACE ON", "tr off", "ZERO", "ZERO CLEAR", "zero status",
                      "RPOS", "RPOS -12.5", "LIMIT RPOS -10 10", "LIMIT CENTER 45", "READ 0x7018", "mode speed", "  speed   -1.5  ", "?", "sp 5", "en", "dis"};
  for (const char* l : ok) TEST_ASSERT_EQUAL_MESSAGE((int)ParseStatus::Ok, (int)parseLine(l).status, l);
}

void test_parser_values() {
  ParseResult r = parseLine("speed -0.05");
  TEST_ASSERT_EQUAL((int)Cmd::Speed, (int)r.cmd.cmd);
  TEST_ASSERT_TRUE(r.cmd.hasValue);
  TEST_ASSERT_EQUAL_INT32(-5, r.cmd.v1);
  r = parseLine("MODE position");
  TEST_ASSERT_EQUAL((int)MotorMode::Position, (int)r.cmd.mode);
  r = parseLine("LIMIT POSITION -90 90.5");
  TEST_ASSERT_EQUAL_INT32(-9000, r.cmd.v1);
  TEST_ASSERT_EQUAL_INT32(9050, r.cmd.v2);
  r = parseLine("TARGET 0x64");
  TEST_ASSERT_EQUAL_UINT32(0x64, r.cmd.u);
  r = parseLine("MONITOR");
  TEST_ASSERT_EQUAL_UINT32(kMonitorDefaultMs, r.cmd.u);
  r = parseLine("ENCODER SET -12000");
  TEST_ASSERT_EQUAL((int)Sub::Set, (int)r.cmd.sub);
  TEST_ASSERT_EQUAL_INT32(-12000, r.cmd.v1);
}

void test_parser_errors() {
  TEST_ASSERT_EQUAL((int)ParseStatus::Empty, (int)parseLine("").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::Empty, (int)parseLine("   \r\n").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::UnknownCommand, (int)parseLine("FLY").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("MODE TURBO").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("SPEED abc").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("SPEED 1.234").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::TooManyArgs, (int)parseLine("SPEED 1 2").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::TooManyArgs, (int)parseLine("ENABLE NOW").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::MissingArg, (int)parseLine("LIMIT CURRENT").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::MissingArg, (int)parseLine("LIMIT POSITION 5").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::MissingArg, (int)parseLine("ENCODER SET").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("MONITOR 10").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("MONITOR 99999").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("WATCHDOG 100").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("TARGET 300").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("TRACE MAYBE").status);
  TEST_ASSERT_EQUAL((int)ParseStatus::TooManyArgs, (int)parseLine("A B C D E F G").status);
  std::string longLine(200, 'A');
  TEST_ASSERT_EQUAL((int)ParseStatus::TooLong, (int)parseLine(longLine.c_str()).status);
}

// ------------------------------------------------------------------ Controller: segurança e transições

struct Rig {
  FakeMotor bus;
  Controller ctl;
  Capture cap;
  Rig() : ctl(bus) {}
};

void test_boot_leaves_output_off_and_disables_leftover() {
  Rig r;
  r.bus.output = true;  // sessão anterior deixou habilitado
  r.ctl.boot(r.cap);
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_TRUE(r.cap.has("BOOT"));
  TEST_ASSERT_EQUAL((int)Output::Off, (int)r.ctl.snapshot().output);
}

void test_boot_no_motor_reports_unknown() {
  Rig r;
  r.bus.down = true;
  r.ctl.boot(r.cap);
  TEST_ASSERT_EQUAL((int)Output::Unknown, (int)r.ctl.snapshot().output);
  TEST_ASSERT_TRUE(r.cap.has("not responding"));
}

void test_setpoint_rejected_while_disabled() {
  Rig r;
  r.ctl.boot(r.cap);
  r.bus.clearLogs();
  std::string l = run(r.ctl, "SPEED 10", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "ERR STATE"));
  TEST_ASSERT_FALSE(r.bus.wrote(kPSpeed));
}

void test_mode_requires_output_disabled() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "MODE SPEED", r.cap);
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(r.bus.output);
  r.bus.clearLogs();
  std::string l = run(r.ctl, "MODE POSITION", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "ERR STATE"));
  TEST_ASSERT_FALSE(r.bus.wrote(kPMode));
  TEST_ASSERT_EQUAL(1, r.bus.mode);
}

void test_mode_change_neutralizes_stale_setpoints() {
  Rig r;
  r.bus.r(kPSpeed) = 123456;  // setpoints herdados de sessão anterior
  r.bus.r(kPCurrent) = 80000;
  r.bus.r(kPPosition) = 999999;
  r.bus.r(kPActPosition) = 4500;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "MODE POSITION", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(4500, r.bus.r(kPPosition));  // alvo = posição atual
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "MODE SPEED", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(0, r.bus.r(kPSpeed));
  TEST_ASSERT_EQUAL_INT32(kDefaultLimits.currentMax, r.bus.r(kPSpdMaxCurrent));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "MODE CURRENT", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(0, r.bus.r(kPCurrent));
}

void test_enable_neutralizes_even_without_mode_command() {
  Rig r;
  r.bus.mode = 1;
  r.bus.r(kPSpeed) = 200000;  // 2000 rpm herdado: não pode ser executado ao habilitar
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(0, r.bus.r(kPSpeed));
  TEST_ASSERT_TRUE(r.bus.output);
  // a ordem importa: o setpoint zero deve ter sido escrito antes do comando de habilitar
  size_t iw = 0, ie = 0;
  for (size_t i = 0; i < r.bus.cmds.size(); ++i) {
    if (r.bus.cmds[i] == kCmdWriteParam && iw == 0) iw = i + 1;
    if (r.bus.cmds[i] == kCmdEnable) ie = i + 1;
  }
  TEST_ASSERT_TRUE(iw > 0 && ie > iw);
}

void test_enable_position_mode_uses_actual_position() {
  Rig r;
  r.bus.mode = 2;
  r.bus.r(kPActPosition) = 12345;
  r.bus.r(kPPosition) = -777777;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(12345, r.bus.r(kPPosition));
}

void test_position_mode_warns_no_speed_limit() {
  Rig r;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "MODE POSITION", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("no speed limit"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("speed limit does not apply"));
}

void test_enable_refused_outside_position_window() {
  Rig r;
  r.bus.mode = 2;
  r.bus.r(kPActPosition) = 400000;  // 4000 graus > janela de 3600
  r.ctl.boot(r.cap);
  std::string l = run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "ERR RANGE"));
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_FALSE(r.bus.sentCmd(kCmdEnable));
}

void test_enable_refused_on_fault() {
  Rig r;
  r.bus.fault = 2;  // travamento
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "ERR FAULT"));
  TEST_ASSERT_FALSE(r.bus.sentCmd(kCmdEnable));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "CLEAR", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
}

void test_enable_lost_reply_forces_disable() {
  Rig r;
  r.ctl.boot(r.cap);
  r.bus.dropEnableReply = true;  // motor habilita, mas a resposta se perde
  std::string l = run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "ERR"));
  TEST_ASSERT_FALSE(r.bus.output);  // o host recuou com DISABLE
}

void test_speed_range_and_wire_encoding() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "SPEED 12.5", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(1250, r.bus.r(kPSpeed));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "SPEED -0.01", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(-1, r.bus.r(kPSpeed));
  r.bus.clearLogs();
  std::string l = run(r.ctl, "SPEED 300.01", r.cap);  // limite padrão: 300 rpm
  TEST_ASSERT_TRUE(startsWith(l, "ERR RANGE"));
  TEST_ASSERT_TRUE(r.bus.writes.empty());
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "SPEED 300", r.cap), "OK"));
}

void test_setpoint_wrong_mode_rejected() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "MODE CURRENT", r.cap);
  run(r.ctl, "ENABLE", r.cap);
  r.bus.clearLogs();
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "SPEED 10", r.cap), "ERR STATE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "POSITION 10", r.cap), "ERR STATE"));
  TEST_ASSERT_TRUE(r.bus.writes.empty());
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "CURRENT 100.5", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(10050, r.bus.r(kPCurrent));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "CURRENT 300.01", r.cap), "ERR RANGE"));
}

void test_position_window_enforced() {
  Rig r;
  r.bus.mode = 2;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "POSITION 3600", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(360000, r.bus.r(kPPosition));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "POSITION 3600.01", r.cap), "ERR RANGE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "POSITION -3600.01", r.cap), "ERR RANGE"));
}

void test_write_readback_mismatch_reported() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  r.bus.ignoreWrites = true;
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "SPEED 50", r.cap), "ERR MISMATCH"));
}

void test_disable_always_works_and_reports_failure_when_link_down() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "DISABLE", r.cap), "OK") || r.cap.has("OK"));
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_EQUAL((int)Output::Off, (int)r.ctl.snapshot().output);
  // com o barramento caído, o host NÃO pode afirmar que desabilitou
  run(r.ctl, "ENABLE", r.cap);
  r.bus.down = true;
  std::string l = run(r.ctl, "DISABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "ERR LINK"));
  TEST_ASSERT_TRUE(l.find("NOT CONFIRMED") != std::string::npos);
  TEST_ASSERT_EQUAL((int)Output::Unknown, (int)r.ctl.snapshot().output);
}

void test_link_loss_and_recovery_forces_off() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_EQUAL((int)Output::On, (int)r.ctl.snapshot().output);
  r.bus.down = true;
  r.cap.clear();
  for (int i = 0; i < 6; ++i) {
    r.bus.t += 300;
    r.ctl.poll(r.cap);
  }
  TEST_ASSERT_EQUAL((int)Link::Lost, (int)r.ctl.snapshot().link);
  TEST_ASSERT_EQUAL((int)Output::Unknown, (int)r.ctl.snapshot().output);
  TEST_ASSERT_TRUE(r.cap.has("LINK_LOST"));
  // motor volta (ainda habilitado, pois o DISABLE não chegou): host deve forçar OFF
  r.bus.down = false;
  r.bus.output = true;
  r.cap.clear();
  r.bus.t += 2000;
  r.ctl.poll(r.cap);
  TEST_ASSERT_TRUE(r.cap.has("LINK_RESTORED"));
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_EQUAL((int)Output::Off, (int)r.ctl.snapshot().output);
}

void test_device_side_changes_detected() {
  Rig r;
  r.bus.mode = 1;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  r.bus.mode = 3;  // alguém trocou o modo pelo botão do RollerCAN
  r.cap.clear();
  r.bus.t += 300;
  r.ctl.poll(r.cap);
  TEST_ASSERT_TRUE(r.cap.has("MODE_CHANGED_ON_DEVICE"));
  TEST_ASSERT_FALSE(r.bus.output);
}

void test_unexpected_output_on_is_disabled() {
  Rig r;
  r.ctl.boot(r.cap);
  r.bus.output = true;  // habilitado fora deste host
  r.cap.clear();
  r.bus.t += 300;
  r.ctl.poll(r.cap);
  TEST_ASSERT_TRUE(r.cap.has("UNEXPECTED_OUTPUT_ON"));
  TEST_ASSERT_FALSE(r.bus.output);
}

void test_watchdog_disables_after_operator_silence() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "WATCHDOG 1000", r.cap);
  run(r.ctl, "ENABLE", r.cap);
  r.bus.t += 500;
  r.ctl.poll(r.cap);
  TEST_ASSERT_TRUE(r.bus.output);
  r.bus.t += 1500;
  r.cap.clear();
  r.ctl.poll(r.cap);
  TEST_ASSERT_FALSE(r.bus.output);
  TEST_ASSERT_TRUE(r.cap.has("WATCHDOG"));
}

void test_limit_changes_need_output_off_and_respect_ceiling() {
  Rig r;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CURRENT 500", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CURRENT 500.01", r.cap), "ERR RANGE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CURRENT 0", r.cap), "ERR RANGE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT SPEED 1501", r.cap), "ERR RANGE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT POSITION 10 -10", r.cap), "ERR RANGE"));
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CURRENT 100", r.cap), "ERR STATE"));
}

void test_limit_current_applied_at_enable() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "LIMIT CURRENT 150", r.cap);
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_EQUAL_INT32(15000, r.bus.r(kPSpdMaxCurrent));
}

void test_never_writes_forbidden_parameters_or_commands() {
  Rig r;
  r.ctl.boot(r.cap);
  const char* script[] = {"MODE SPEED", "ENABLE", "SPEED 5", "SPEED 0", "DISABLE", "MODE POSITION", "ENABLE",
                          "POSITION 10", "DISABLE", "MODE CURRENT", "ENABLE", "CURRENT 10", "DISABLE",
                          "MODE ENCODER", "ENCODER SET 5", "PID", "ERRORS", "CLEAR", "INFO", "STATUS", "CAN",
                          "BITRATE SCAN", "BITRATE 500000", "TARGET 0x64", "TARGET 0xA8", "WATCHDOG 1000"};
  for (const char* s : script) run(r.ctl, s, r.cap);
  for (auto& w : r.bus.writes)
    TEST_ASSERT_TRUE_MESSAGE(isWriteAllowed(w.first), "write outside allow-list");
  for (uint8_t c : r.bus.cmds) {
    TEST_ASSERT_NOT_EQUAL(0x07, c);  // CAN ID
    TEST_ASSERT_NOT_EQUAL(0x0A, c);  // salvar flash
    TEST_ASSERT_NOT_EQUAL(0x0B, c);  // bitrate do motor
    TEST_ASSERT_NOT_EQUAL(0x0C, c);
    TEST_ASSERT_NOT_EQUAL(0x0D, c);
    TEST_ASSERT_NOT_EQUAL(0x0E, c);
    TEST_ASSERT_NOT_EQUAL(0x0F, c);
  }
}

void test_info_tolerates_old_firmware() {
  Rig r;
  r.bus.fw3 = false;
  r.ctl.boot(r.cap);
  std::string l = run(r.ctl, "INFO", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "OK"));
  TEST_ASSERT_TRUE(r.cap.has("motor.fw_version=n/a"));
}

void test_info_reads_firmware_version() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "INFO", r.cap);
  TEST_ASSERT_TRUE(r.cap.has("motor.fw_version=3"));
}

void test_bitrate_scan_finds_and_does_not_touch_motor() {
  Rig r;
  r.ctl.boot(r.cap);
  std::string l = run(r.ctl, "BITRATE 500000", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "OK"));
  TEST_ASSERT_EQUAL_UINT32(500000, r.bus.br);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "BITRATE 250000", r.cap), "ERR RANGE"));
  TEST_ASSERT_FALSE(r.bus.sentCmd(0x0B));
}

void test_bitrate_scan_failure_restores_original() {
  Rig r;
  r.bus.down = true;
  r.bus.br = 500000;
  std::string l = run(r.ctl, "BITRATE SCAN", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "ERR LINK"));
  TEST_ASSERT_EQUAL_UINT32(500000, r.bus.br);
}

void test_target_change_blocked_while_enabled() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "TARGET 0x64", r.cap), "ERR STATE"));
  run(r.ctl, "DISABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "TARGET 0xFE", r.cap), "ERR RANGE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "TARGET 0x64", r.cap), "OK"));
}

void test_status_reports_link_error_without_motor() {
  Rig r;
  r.bus.down = true;
  r.ctl.boot(r.cap);
  std::string l = run(r.ctl, "STATUS", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "ERR LINK"));
}

void test_help_topics() {
  Rig r;
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "HELP", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("ENABLE"));
  TEST_ASSERT_TRUE(r.cap.has("SPEED"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "HELP EXAMPLES", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "HELP NOPE", r.cap), "ERR BAD_ARG"));
}

void test_parse_errors_become_err_lines() {
  Rig r;
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "SPEED 1.234", r.cap), "ERR BAD_ARG"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "FLY", r.cap), "ERR UNKNOWN_CMD"));
  r.cap.clear();
  r.ctl.execute(parseLine(""), r.cap);
  TEST_ASSERT_TRUE(r.cap.lines.empty());  // linha vazia: sem resposta
}

// ------------------------------------------------------------------ firmware legado (< V3), observado em bancada

void test_legacy_boot_and_health_without_status_query() {
  Rig r;
  r.bus.legacy = true;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(r.cap.has("LEGACY_FW"));
  TEST_ASSERT_TRUE(r.cap.has("output OFF (confirmed)"));
  TEST_ASSERT_EQUAL((int)Output::Off, (int)r.ctl.snapshot().output);
  r.cap.clear();
  for (int i = 0; i < 8; ++i) {
    r.bus.t += 300;
    r.ctl.poll(r.cap);
  }
  TEST_ASSERT_FALSE(r.cap.has("LINK_LOST"));
  TEST_ASSERT_EQUAL((int)Link::Up, (int)r.ctl.snapshot().link);
  std::string l = run(r.ctl, "STATUS", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "OK"));
  TEST_ASSERT_TRUE(r.cap.has("motor_fw=legacy"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ERRORS", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("fault=unknown"));
}

void test_legacy_enable_speed_disable() {
  Rig r;
  r.bus.legacy = true;
  r.bus.r(kPSpeed) = 150000;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "MODE SPEED", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(0, r.bus.r(kPSpeed));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "SPEED 5", r.cap), "OK"));
  r.bus.t += 300;
  r.ctl.poll(r.cap);
  TEST_ASSERT_TRUE(r.bus.output);  // nenhuma reação espúria
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "DISABLE", r.cap), "OK"));
  TEST_ASSERT_FALSE(r.bus.output);
}

void test_legacy_fault_seen_in_enable_reply() {
  Rig r;
  r.bus.legacy = true;
  r.bus.fault = 2;  // stall: só aparece nos quadros de resposta a comandos
  r.ctl.boot(r.cap);
  std::string l = run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(l, "ERR FAULT"));
  TEST_ASSERT_FALSE(r.bus.sentCmd(kCmdEnable));  // falha vista na resposta da neutralização
  TEST_ASSERT_FALSE(r.bus.output);
  // a falha agora é conhecida (origem: resposta a comando) e bloqueia novo ENABLE sem nova tentativa
  r.bus.clearLogs();
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "ERR FAULT"));
  TEST_ASSERT_FALSE(r.bus.sentCmd(kCmdEnable));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "CLEAR", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
}

void test_legacy_stall_while_running_detected() {
  Rig r;
  r.bus.legacy = true;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  run(r.ctl, "SPEED 20", r.cap);
  r.bus.fault = 2;  // stall durante o movimento; 0x7004 continua 1 na V2
  r.cap.clear();
  r.bus.t += 300;
  r.ctl.poll(r.cap);
  TEST_ASSERT_TRUE(r.cap.has("FAULT stall"));
  TEST_ASSERT_FALSE(r.bus.output);
  for (auto& w : r.bus.writes) TEST_ASSERT_TRUE(isWriteAllowed(w.first));
}

void test_legacy_mode_change_on_device_detected() {
  Rig r;
  r.bus.legacy = true;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  r.bus.mode = 2;
  r.cap.clear();
  r.bus.t += 300;
  r.ctl.poll(r.cap);
  TEST_ASSERT_TRUE(r.cap.has("MODE_CHANGED_ON_DEVICE"));
  TEST_ASSERT_FALSE(r.bus.output);
}

void test_legacy_info_reports_na() {
  Rig r;
  r.bus.legacy = true;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "INFO", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("motor.fw_version=legacy"));
}

// ------------------------------------------------------------------ Missão 002A: referência relativa

void test_zero_requires_output_off_confirmed_and_link() {
  Rig r;
  r.bus.r(kPActPosition) = 12345;
  r.ctl.boot(r.cap);
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ZERO", r.cap), "ERR STATE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ZERO CLEAR", r.cap), "ERR STATE"));
  TEST_ASSERT_FALSE(r.ctl.snapshot().zeroValid);
  run(r.ctl, "DISABLE", r.cap);
  r.bus.down = true;  // sem enlace / estado da saída não confirmável
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ZERO", r.cap), "ERR LINK"));
  TEST_ASSERT_FALSE(r.ctl.snapshot().zeroValid);
}

void test_zero_sets_reference_without_writing_motor() {
  Rig r;
  r.bus.r(kPActPosition) = 38764300;
  r.ctl.boot(r.cap);
  TEST_ASSERT_EQUAL_STRING("boot", r.ctl.snapshot().zeroReason);
  const Limits before = r.ctl.snapshot().limits;
  r.bus.clearLogs();
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ZERO", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.ctl.snapshot().zeroValid);
  TEST_ASSERT_EQUAL_INT32(38764300, r.ctl.snapshot().zeroAbs);
  TEST_ASSERT_TRUE(r.bus.writes.empty());       // nenhuma escrita
  TEST_ASSERT_FALSE(r.bus.sentCmd(kCmdEnable));
  TEST_ASSERT_EQUAL_INT32(before.posMin, r.ctl.snapshot().limits.posMin);  // limites absolutos intactos
  TEST_ASSERT_EQUAL_INT32(before.posMax, r.ctl.snapshot().limits.posMax);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ZERO STATUS", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("position.actual_turns=1076"));
  TEST_ASSERT_TRUE(r.cap.has("position.actual_residual_deg=283.00"));
  TEST_ASSERT_TRUE(r.cap.has("position.actual_rel_deg=0.00"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ZERO CLEAR", r.cap), "OK"));
  TEST_ASSERT_FALSE(r.ctl.snapshot().zeroValid);
  TEST_ASSERT_EQUAL_STRING("cleared", r.ctl.snapshot().zeroReason);
  TEST_ASSERT_TRUE(r.bus.writes.empty());
}

void test_rpos_and_relative_limits_need_zero() {
  Rig r;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "RPOS 10", r.cap), "ERR NO_ZERO"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "RPOS", r.cap), "ERR NO_ZERO"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT RPOS -10 10", r.cap), "ERR NO_ZERO"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 10", r.cap), "ERR NO_ZERO"));
}

void test_center_and_relative_limits_stored_absolute_and_survive_new_zero() {
  Rig r;
  r.bus.r(kPActPosition) = 1000000;  // 10000 graus
  r.ctl.boot(r.cap);
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 90", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(1000000 - 9000, r.ctl.snapshot().limits.posMin);
  TEST_ASSERT_EQUAL_INT32(1000000 + 9000, r.ctl.snapshot().limits.posMax);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT RPOS -10 45.5", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(1000000 - 1000, r.ctl.snapshot().limits.posMin);
  TEST_ASSERT_EQUAL_INT32(1000000 + 4550, r.ctl.snapshot().limits.posMax);
  // novo zero em outro lugar: os limites absolutos NÃO se deslocam
  r.bus.r(kPActPosition) = 1020000;
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_EQUAL_INT32(1000000 - 1000, r.ctl.snapshot().limits.posMin);
  TEST_ASSERT_EQUAL_INT32(1000000 + 4550, r.ctl.snapshot().limits.posMax);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("limits.position_rel_deg=-210.00..-154.50"));
}

void test_relative_limits_validation() {
  Rig r;
  r.bus.r(kPActPosition) = 0;
  r.ctl.boot(r.cap);
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT RPOS 10 -10", r.cap), "ERR RANGE"));    // ordem
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 0", r.cap), "ERR RANGE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 36000.01", r.cap), "ERR RANGE"));  // largura > 72000
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT RPOS -21000000 21000000", r.cap), "ERR RANGE"));
  run(r.ctl, "ENABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 10", r.cap), "ERR STATE"));        // saída ON
}

void test_relative_limits_overflow_near_extreme_zero() {
  Rig r;
  r.bus.r(kPActPosition) = kCentiMax - 100;  // posição absoluta extrema
  r.ctl.boot(r.cap);
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 10", r.cap), "ERR RANGE"));  // não representável
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "RPOS 10", r.cap), "ERR RANGE"));
}

void test_rpos_converts_to_absolute_target() {
  Rig r;
  r.bus.mode = 2;
  r.bus.r(kPActPosition) = 500000;  // 5000 graus: fora da janela padrão de +-3600
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "ERR RANGE"));  // recusado fora da janela
  run(r.ctl, "ZERO", r.cap);
  run(r.ctl, "LIMIT CENTER 90", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "RPOS 10", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(501000, r.bus.r(kPPosition));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "RPOS 90.01", r.cap), "ERR RANGE"));  // fora da janela
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "POSITION 5005", r.cap), "OK"));    // absoluto mantém semântica
  TEST_ASSERT_EQUAL_INT32(500500, r.bus.r(kPPosition));
}

void test_zero_invalidated_on_link_loss_and_not_restored() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "ZERO", r.cap);
  r.bus.down = true;
  r.cap.clear();
  for (int i = 0; i < 6; ++i) {
    r.bus.t += 300;
    r.ctl.poll(r.cap);
  }
  TEST_ASSERT_FALSE(r.ctl.snapshot().zeroValid);
  TEST_ASSERT_EQUAL_STRING("link lost", r.ctl.snapshot().zeroReason);
  TEST_ASSERT_TRUE(r.cap.has("ZERO_INVALIDATED link lost"));
  r.bus.down = false;
  r.bus.t += 2000;
  r.ctl.poll(r.cap);
  TEST_ASSERT_EQUAL((int)Link::Up, (int)r.ctl.snapshot().link);
  TEST_ASSERT_FALSE(r.ctl.snapshot().zeroValid);  // não restaurado
}

void test_zero_invalidated_on_target_and_bitrate_change() {
  Rig r;
  r.ctl.boot(r.cap);
  run(r.ctl, "ZERO", r.cap);
  run(r.ctl, "TARGET 0x64", r.cap);
  TEST_ASSERT_FALSE(r.ctl.snapshot().zeroValid);
  TEST_ASSERT_EQUAL_STRING("target changed", r.ctl.snapshot().zeroReason);
  run(r.ctl, "TARGET 0xA8", r.cap);
  run(r.ctl, "PING", r.cap);
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_TRUE(r.ctl.snapshot().zeroValid);
  run(r.ctl, "BITRATE 1000000", r.cap);  // mesmo bitrate: referência mantida
  TEST_ASSERT_TRUE(r.ctl.snapshot().zeroValid);
  run(r.ctl, "BITRATE 500000", r.cap);
  TEST_ASSERT_FALSE(r.ctl.snapshot().zeroValid);
  TEST_ASSERT_EQUAL_STRING("bitrate changed", r.ctl.snapshot().zeroReason);
}

void test_zero_changes_bump_revision() {
  Rig r;
  r.ctl.boot(r.cap);
  uint32_t rev = r.ctl.snapshot().rev;
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_NOT_EQUAL(rev, r.ctl.snapshot().rev);
  rev = r.ctl.snapshot().rev;
  run(r.ctl, "ZERO STATUS", r.cap);
  TEST_ASSERT_EQUAL_UINT32(rev, r.ctl.snapshot().rev);  // consulta não altera
  run(r.ctl, "ZERO CLEAR", r.cap);
  TEST_ASSERT_NOT_EQUAL(rev, r.ctl.snapshot().rev);
}

void test_read_diagnostic_is_read_only() {
  Rig r;
  r.ctl.boot(r.cap);
  r.bus.r(kPSpdMaxCurrent) = 120000;
  r.bus.clearLogs();
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "READ 0x7018", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("param.0x7018=120000"));
  TEST_ASSERT_TRUE(r.bus.writes.empty());
  TEST_ASSERT_EQUAL((int)ParseStatus::BadArg, (int)parseLine("READ 0x7100").status);
}

// ------------------------------------------------------------------ política de limites revisada (002A)

void test_accumulated_position_center_3600_and_enable() {
  Rig r;
  r.bus.mode = 2;
  r.bus.r(kPActPosition) = 38764300;  // ~387.643 graus acumulados
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "ERR RANGE"));  // fora da janela padrão
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ZERO", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 3600", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(38764300 - 360000, r.ctl.snapshot().limits.posMin);
  TEST_ASSERT_EQUAL_INT32(38764300 + 360000, r.ctl.snapshot().limits.posMax);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "RPOS -90", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(38764300 - 9000, r.bus.r(kPPosition));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "RPOS 3600.01", r.cap), "ERR RANGE"));
}

void test_negative_accumulated_position() {
  Rig r;
  r.bus.mode = 2;
  r.bus.r(kPActPosition) = -38764300;
  r.ctl.boot(r.cap);
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 3600", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(-38764300 - 360000, r.ctl.snapshot().limits.posMin);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ZERO STATUS", r.cap), "OK"));
  TEST_ASSERT_TRUE(r.cap.has("position.actual_turns=-1077"));
  TEST_ASSERT_TRUE(r.cap.has("position.actual_residual_deg=77.00"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "OK"));
  // janela absoluta direta em coordenada acumulada (antes recusada pelo teto absoluto)
  run(r.ctl, "DISABLE", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT POSITION -391000 -384000", r.cap), "OK"));
}

void test_window_width_limit() {
  Rig r;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT POSITION 0 72000", r.cap), "OK"));        // largura máxima exata
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT POSITION 0 72000.01", r.cap), "ERR RANGE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT POSITION -21000000 21000000", r.cap), "ERR RANGE"));  // overflow de largura
  TEST_ASSERT_TRUE(r.cap.has(">21000000"));
  r.bus.r(kPActPosition) = 0;
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 36000", r.cap), "OK"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 36000.01", r.cap), "ERR RANGE"));
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT RPOS -40000 40000", r.cap), "ERR RANGE"));
  // falhas não alteram a janela vigente
  TEST_ASSERT_EQUAL_INT32(-3600000, r.ctl.snapshot().limits.posMin);
  TEST_ASSERT_EQUAL_INT32(3600000, r.ctl.snapshot().limits.posMax);
}

void test_limits_near_protocol_extremes() {
  Rig r;
  r.ctl.boot(r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT POSITION 20928000 21000000", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(kCentiMax, r.ctl.snapshot().limits.posMax);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT POSITION -21000000 -20999999.99", r.cap), "OK"));
  TEST_ASSERT_EQUAL_INT32(-kCentiMax, r.ctl.snapshot().limits.posMin);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT POSITION 21000000 21000000.01", r.cap), "ERR BAD_ARG"));  // não representável
  r.bus.r(kPActPosition) = -kCentiMax + 50;
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT CENTER 1", r.cap), "ERR RANGE"));   // -kCentiMax - 50: overflow
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "LIMIT RPOS 0 100", r.cap), "OK"));        // representável
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "RPOS -1", r.cap), "ERR"));                 // fora da janela ou saída OFF
}

void test_enable_refused_outside_relative_window() {
  Rig r;
  r.bus.mode = 2;
  r.bus.r(kPActPosition) = 38764300;
  r.ctl.boot(r.cap);
  run(r.ctl, "ZERO", r.cap);
  run(r.ctl, "LIMIT CENTER 10", r.cap);
  r.bus.r(kPActPosition) = 38764300 + 1001;  // eixo girado à mão 10,01 graus além da janela
  r.bus.clearLogs();
  TEST_ASSERT_TRUE(startsWith(run(r.ctl, "ENABLE", r.cap), "ERR RANGE"));
  TEST_ASSERT_FALSE(r.bus.sentCmd(kCmdEnable));
  TEST_ASSERT_FALSE(r.bus.output);
}

void test_new_zero_preserves_absolute_window_at_accumulated_position() {
  Rig r;
  r.bus.r(kPActPosition) = 38764300;
  r.ctl.boot(r.cap);
  run(r.ctl, "ZERO", r.cap);
  run(r.ctl, "LIMIT CENTER 3600", r.cap);
  const Limits l = r.ctl.snapshot().limits;
  r.bus.r(kPActPosition) = 38800000;
  run(r.ctl, "ZERO", r.cap);
  TEST_ASSERT_EQUAL_INT32(l.posMin, r.ctl.snapshot().limits.posMin);
  TEST_ASSERT_EQUAL_INT32(l.posMax, r.ctl.snapshot().limits.posMax);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_parse_centi_valid);
  RUN_TEST(test_parse_centi_invalid);
  RUN_TEST(test_parse_int_uint);
  RUN_TEST(test_format_centi);
  RUN_TEST(test_roundtrip_centi);
  RUN_TEST(test_turns_residual);
  RUN_TEST(test_abs_rel_conversions_and_overflow);
  RUN_TEST(test_encode_manufacturer_examples);
  RUN_TEST(test_decode_status_frame);
  RUN_TEST(test_decode_param_reply_and_matching);
  RUN_TEST(test_discovery_reply_matching);
  RUN_TEST(test_write_allow_list);
  RUN_TEST(test_parser_required_commands);
  RUN_TEST(test_parser_values);
  RUN_TEST(test_parser_errors);
  RUN_TEST(test_boot_leaves_output_off_and_disables_leftover);
  RUN_TEST(test_boot_no_motor_reports_unknown);
  RUN_TEST(test_setpoint_rejected_while_disabled);
  RUN_TEST(test_mode_requires_output_disabled);
  RUN_TEST(test_mode_change_neutralizes_stale_setpoints);
  RUN_TEST(test_enable_neutralizes_even_without_mode_command);
  RUN_TEST(test_enable_position_mode_uses_actual_position);
  RUN_TEST(test_position_mode_warns_no_speed_limit);
  RUN_TEST(test_enable_refused_outside_position_window);
  RUN_TEST(test_enable_refused_on_fault);
  RUN_TEST(test_enable_lost_reply_forces_disable);
  RUN_TEST(test_speed_range_and_wire_encoding);
  RUN_TEST(test_setpoint_wrong_mode_rejected);
  RUN_TEST(test_position_window_enforced);
  RUN_TEST(test_write_readback_mismatch_reported);
  RUN_TEST(test_disable_always_works_and_reports_failure_when_link_down);
  RUN_TEST(test_link_loss_and_recovery_forces_off);
  RUN_TEST(test_device_side_changes_detected);
  RUN_TEST(test_unexpected_output_on_is_disabled);
  RUN_TEST(test_watchdog_disables_after_operator_silence);
  RUN_TEST(test_limit_changes_need_output_off_and_respect_ceiling);
  RUN_TEST(test_limit_current_applied_at_enable);
  RUN_TEST(test_never_writes_forbidden_parameters_or_commands);
  RUN_TEST(test_info_tolerates_old_firmware);
  RUN_TEST(test_info_reads_firmware_version);
  RUN_TEST(test_bitrate_scan_finds_and_does_not_touch_motor);
  RUN_TEST(test_bitrate_scan_failure_restores_original);
  RUN_TEST(test_target_change_blocked_while_enabled);
  RUN_TEST(test_status_reports_link_error_without_motor);
  RUN_TEST(test_help_topics);
  RUN_TEST(test_parse_errors_become_err_lines);
  RUN_TEST(test_zero_requires_output_off_confirmed_and_link);
  RUN_TEST(test_zero_sets_reference_without_writing_motor);
  RUN_TEST(test_rpos_and_relative_limits_need_zero);
  RUN_TEST(test_center_and_relative_limits_stored_absolute_and_survive_new_zero);
  RUN_TEST(test_relative_limits_validation);
  RUN_TEST(test_relative_limits_overflow_near_extreme_zero);
  RUN_TEST(test_rpos_converts_to_absolute_target);
  RUN_TEST(test_zero_invalidated_on_link_loss_and_not_restored);
  RUN_TEST(test_zero_invalidated_on_target_and_bitrate_change);
  RUN_TEST(test_zero_changes_bump_revision);
  RUN_TEST(test_read_diagnostic_is_read_only);
  RUN_TEST(test_accumulated_position_center_3600_and_enable);
  RUN_TEST(test_negative_accumulated_position);
  RUN_TEST(test_window_width_limit);
  RUN_TEST(test_limits_near_protocol_extremes);
  RUN_TEST(test_enable_refused_outside_relative_window);
  RUN_TEST(test_new_zero_preserves_absolute_window_at_accumulated_position);
  RUN_TEST(test_legacy_boot_and_health_without_status_query);
  RUN_TEST(test_legacy_enable_speed_disable);
  RUN_TEST(test_legacy_fault_seen_in_enable_reply);
  RUN_TEST(test_legacy_stall_while_running_detected);
  RUN_TEST(test_legacy_mode_change_on_device_detected);
  RUN_TEST(test_legacy_info_reports_na);
  return UNITY_END();
}
