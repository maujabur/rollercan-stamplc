#include "controller.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "help.h"
#include "units.h"

namespace rcl {

using namespace proto;

namespace {

struct Cs {  // centi -> texto, para uso em argumentos de printf
  char b[16];
  explicit Cs(int32_t c) { formatCenti(b, sizeof b, c); }
};

const char* outName(Output o) { return o == Output::On ? "ON" : (o == Output::Off ? "OFF" : "UNKNOWN"); }
const char* linkName(Link l) { return l == Link::Up ? "UP" : (l == Link::Lost ? "LOST" : "UNKNOWN"); }

bool validMode(int32_t v) { return v >= 1 && v <= 4; }

void faultList(uint8_t fault, char* buf, size_t n) {
  buf[0] = '\0';
  if (!fault) {
    snprintf(buf, n, "none");
    return;
  }
  for (uint8_t b = 0; b < 3; ++b) {
    if (fault & (1u << b)) {
      size_t l = strlen(buf);
      snprintf(buf + l, n - l, "%s%s", l ? "," : "", faultName(b));
    }
  }
}

// Descrição dos bits de falha com a origem: atual (0x02), última resposta a comando, ou desconhecida.
void faultDesc(uint8_t fault, bool fresh, bool known, char* buf, size_t n) {
  if (!fresh && !known) {
    snprintf(buf, n, "unknown(no_status_query_fw<V3)");
    return;
  }
  char fl[40];
  faultList(fault, fl, sizeof fl);
  snprintf(buf, n, "%s%s", fl, fresh ? "" : "(from_last_command_reply)");
}

bool bitrateAllowed(uint32_t bps) { return bps == 1000000 || bps == 500000 || bps == 125000; }

}  // namespace

// ---------------------------------------------------------------- saída

void Controller::reply(LineSink& out, const char* fmt, ...) {
  char buf[200];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  out.line(buf);
}

void Controller::event(LineSink& out, const char* fmt, ...) {
  char buf[200];
  buf[0] = '!';
  buf[1] = ' ';
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf + 2, sizeof buf - 2, fmt, ap);
  va_end(ap);
  out.line(buf);
  snprintf(s_.lastEvent, sizeof s_.lastEvent, "%s", buf + 2);
  s_.eventSeq++;
}

void Controller::error(LineSink& out, const char* code, const char* fmt, ...) {
  char buf[200];
  int n = snprintf(buf, sizeof buf, "ERR %s ", code);
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf + n, sizeof buf - n, fmt, ap);
  va_end(ap);
  out.line(buf);
}

void Controller::ok(LineSink& out) { out.line("OK"); }

void Controller::linkFail(LineSink& out, const char* what, DErr e) {
  if (e == DErr::Mismatch) {
    error(out, "MISMATCH", "%s: readback differs from value written (device clamped or ignored it)", what);
  } else if (e == DErr::NotAllowed) {
    error(out, "INTERNAL", "%s: write blocked by allow-list", what);
  } else {
    error(out, "LINK", "%s: no response from motor 0x%02X (check power 6-16 V, wiring, BITRATE)", what, drv_.target());
  }
}

// ---------------------------------------------------------------- auxiliares

void Controller::noteStatus(const StatusInfo& st) {
  s_.sysState = st.state;
  s_.fault = st.fault;
  s_.faultKnown = true;
  if (validMode(st.mode)) s_.mode = static_cast<MotorMode>(st.mode);
  s_.link = Link::Up;
  s_.lastOkMs = bus_.nowMs();
  s_.failStreak = 0;
}

// Estado do motor. Com firmware V3+ usa a consulta 0x02. Se o motor não responde a 0x02 mas responde
// a 0x11, assume firmware anterior ao V3 (observado em bancada em 2026-12-28) e monta o estado por leituras.
// fresh=false: bits de falha são os últimos conhecidos (de respostas a comandos), não atuais.
DErr Controller::getStatus(StatusInfo& st, bool& fresh, LineSink* out) {
  if (!s_.legacyFw) {
    DErr e = drv_.status(st);
    if (e == DErr::Ok) {
      noteStatus(st);
      fresh = true;
      return e;
    }
    if (e != DErr::Timeout) return e;
  }
  int32_t on = 0, mode = 0;
  DErr e = drv_.read(kPOutput, on);
  if (e == DErr::Ok) e = drv_.read(kPMode, mode);
  if (e != DErr::Ok) return e;
  if (!s_.legacyFw) {
    s_.legacyFw = true;
    if (out)
      event(*out, "LEGACY_FW motor 0x%02X answers reads (0x11) but not status query (0x02): firmware older than V3 "
            "assumed. Fault bits only from command replies.", drv_.target());
  }
  st.motorId = drv_.target();
  st.hostId = kHostId;
  st.mode = validMode(mode) ? static_cast<uint8_t>(mode) : 0;
  st.state = s_.sysState;
  st.fault = s_.fault;
  st.speedRpm = st.posDeg = st.currentMa = 0;
  st.vinV = -1;  // desconhecido
  if (validMode(mode)) s_.mode = static_cast<MotorMode>(mode);
  s_.link = Link::Up;
  s_.lastOkMs = bus_.nowMs();
  s_.failStreak = 0;
  fresh = false;
  // 0x7004 reflete o pedido de saída; na V2 vale 1 mesmo se a ponte não ligou (falha). Ver firmware-interno.md.
  st.state = on ? (s_.fault ? 2 : 1) : (s_.fault ? 2 : 0);
  return DErr::Ok;
}

// Escrita confirmada; captura os bits de falha do quadro de status que o motor devolve.
DErr Controller::writeV(uint16_t index, int32_t value, int32_t tol) {
  StatusInfo st;
  DErr e = drv_.writeVerified(index, value, tol, &st);
  if (st.motorId == drv_.target() && e != DErr::Timeout && e != DErr::TxFail && e != DErr::NotAllowed) noteStatus(st);
  return e;
}

DErr Controller::readOutput(bool& on) {
  int32_t v = 0;
  DErr e = drv_.read(kPOutput, v);
  if (e == DErr::Ok) on = (v != 0);
  return e;
}

DErr Controller::readMode(MotorMode& m) {
  int32_t v = 0;
  DErr e = drv_.read(kPMode, v);
  if (e != DErr::Ok) return e;
  m = validMode(v) ? static_cast<MotorMode>(v) : MotorMode::Unknown;
  return DErr::Ok;
}

// Coloca setpoints do modo em valores neutros, sem movimento, e aplica o limite de corrente.
DErr Controller::neutralize(MotorMode m, LineSink* out) {
  DErr e = DErr::Ok;
  switch (m) {
    case MotorMode::Speed:
      e = writeV(kPSpeed, 0);
      if (e == DErr::Ok) e = writeV(kPSpdMaxCurrent, s_.limits.currentMax);
      if (e == DErr::Ok) s_.speedTarget = 0;
      break;
    case MotorMode::Position: {
      int32_t actual = 0;
      e = drv_.read(kPActPosition, actual);  // alvo = posição atual: habilitar não gera movimento
      if (e == DErr::Ok) e = writeV(kPPosition, actual);
      if (e == DErr::Ok) e = writeV(kPPosMaxCurrent, s_.limits.currentMax);
      if (e == DErr::Ok) s_.posTarget = actual;
      break;
    }
    case MotorMode::Current:
      e = writeV(kPCurrent, 0);
      if (e == DErr::Ok) s_.curTarget = 0;
      break;
    default:
      break;
  }
  (void)out;
  return e;
}

// Envia DISABLE e confirma por leitura. Atualiza a crença de saída.
bool Controller::disableConfirmed(LineSink* out, bool announce) {
  StatusInfo st;
  DErr e = drv_.setOutput(false, &st);
  if (e == DErr::Ok) {
    noteStatus(st);
    bool on = true;
    DErr r = readOutput(on);
    if (r == DErr::Ok && on) {  // um segundo envio antes de desistir
      drv_.setOutput(false, &st);
      r = readOutput(on);
    }
    if (r == DErr::Ok && !on) {
      s_.output = Output::Off;
      s_.disableUnconfirmed = false;
      return true;
    }
    if (r != DErr::Ok) {  // confirmação indisponível, mas o motor reconheceu o comando
      s_.output = Output::Off;
      s_.disableUnconfirmed = false;
      if (announce && out) event(*out, "DISABLE acknowledged, readback unavailable");
      return true;
    }
  }
  s_.output = Output::Unknown;
  s_.disableUnconfirmed = true;
  return false;
}

// Tensão de entrada do StamPLC. É repassada ao PWR-CAN: abaixo de 6 V o RollerCAN pode não ligar;
// acima de 16 V ele pode ser danificado.
void Controller::hostSupply(LineSink& out, bool warnOnly) {
  if (!build_.hostSupplyCentiV) return;
  int32_t v = 0;
  if (!build_.hostSupplyCentiV(v)) {
    if (!warnOnly) reply(out, "host.supply_V=n/a");
    return;
  }
  const bool ok = v >= kVinMinCenti && v <= kVinMaxCenti;
  if (!warnOnly) {
    reply(out, "host.supply_V=%s pwrcan_in_rollercan_range=%s", Cs(v).b, ok ? "yes" : "NO(6-16V)");
  } else if (!ok) {
    event(out, "HOST_SUPPLY %s V outside RollerCAN range 6-16 V (PWR-CAN follows StamPLC input; USB alone may not power the motor)",
          Cs(v).b);
  }
}

// ---------------------------------------------------------------- execução

void Controller::execute(const ParseResult& pr, LineSink& out) {
  if (pr.status == ParseStatus::Empty) return;
  if (pr.status != ParseStatus::Ok) {
    error(out, parseStatusName(pr.status), "%s", pr.msg);
    return;
  }
  lastOpMs_ = bus_.nowMs();
  const Command& c = pr.cmd;
  // Conflito de edição: um comando condicionado (interface local) só é aplicado se o estado de controle
  // não mudou desde que o operador começou a editar. DISABLE nunca é condicionado.
  if (c.expectRev && c.cmd != Cmd::Disable && c.expectRev != s_.rev) {
    error(out, "CONFLICT", "state changed since the edit started (rev %lu -> %lu); nothing applied",
          static_cast<unsigned long>(c.expectRev), static_cast<unsigned long>(s_.rev));
    return;
  }
  struct RevGuard {
    Controller* c;
    ~RevGuard() { c->bumpRev(); }
  } guard{this};
  switch (c.cmd) {
    case Cmd::Help: cmdHelp(c, out); break;
    case Cmd::Info: cmdInfo(out); break;
    case Cmd::Status: cmdStatus(out); break;
    case Cmd::Mode: cmdMode(c, out); break;
    case Cmd::Speed:
    case Cmd::Position:
    case Cmd::Current: cmdSetpoint(c, out); break;
    case Cmd::Encoder: cmdEncoder(c, out); break;
    case Cmd::Enable: cmdEnable(out); break;
    case Cmd::Disable: cmdDisable(out); break;
    case Cmd::Monitor: cmdMonitor(c, out); break;
    case Cmd::Limit: cmdLimit(c, out); break;
    case Cmd::Pid: cmdPid(c, out); break;
    case Cmd::Errors: cmdErrors(out); break;
    case Cmd::Clear: cmdClear(out); break;
    case Cmd::Can: cmdCan(out); break;
    case Cmd::Bitrate: cmdBitrate(c, out); break;
    case Cmd::Ping: cmdPing(out); break;
    case Cmd::Target: cmdTarget(c, out); break;
    case Cmd::Watchdog: cmdWatchdog(c, out); break;
    case Cmd::Trace: cmdTrace(c, out); break;
    case Cmd::Zero: cmdZero(c, out); break;
    case Cmd::RPos: cmdRPos(c, out); break;
    case Cmd::Read: cmdRead(c, out); break;
    case Cmd::None: break;
  }
}

void Controller::cmdHelp(const Command& c, LineSink& out) {
  if (!printHelp(out, c.topic)) {
    error(out, "BAD_ARG", "unknown help topic '%s' (CMD, UNITS, SAFETY, EXAMPLES)", c.topic);
    return;
  }
  ok(out);
}

void Controller::cmdInfo(LineSink& out) {
  reply(out, "fw=%s version=%s git=%s", build_.name, build_.version, build_.git);
  reply(out, "can.tx_gpio=%d can.rx_gpio=%d can.bitrate=%lu host_id=0x%02X target=0x%02X", build_.canTxPin,
        build_.canRxPin, static_cast<unsigned long>(bus_.bitrate()), kHostId, drv_.target());
  reply(out, "limits.speed_rpm=%s limits.current_mA=%s limits.position_deg=%s..%s", Cs(s_.limits.speedMax).b,
        Cs(s_.limits.currentMax).b, Cs(s_.limits.posMin).b, Cs(s_.limits.posMax).b);
  hostSupply(out, false);
  if (build_.uiInfo && build_.uiInfo[0]) reply(out, "ui.%s", build_.uiInfo);
  if (drv_.ping() != DErr::Ok) {
    reply(out, "motor.link=NO_RESPONSE");
    ok(out);
    return;
  }
  reply(out, "motor.link=RESPONDING");
  if (s_.legacyFw) {
    reply(out, "motor.fw_version=legacy(<V3) evidence=no reply to 0x02; 0x11 on 0x7060+ returns zeroed data without index echo");
    reply(out, "motor.identity=n/a (UID/product/CAN-config registers exist only in V3+)");
    ok(out);
    return;
  }
  struct Item { const char* name; uint16_t idx; };
  static const Item items[] = {
      {"motor.fw_version", kPFwVersion}, {"motor.device_id", kPDeviceId}, {"motor.can_id", kPCanId},
      {"motor.can_baud_index", kPCanBaudIndex}, {"motor.comm_mode", kPCommMode}, {"motor.i2c_addr", kPI2cAddr}};
  for (const Item& it : items) {
    int32_t v;
    if (drv_.read(it.idx, v) == DErr::Ok) reply(out, "%s=%ld", it.name, static_cast<long>(v));
    else reply(out, "%s=n/a", it.name);
  }
  int32_t u[3];
  if (drv_.read(kPUid0, u[0]) == DErr::Ok && drv_.read(kPUid1, u[1]) == DErr::Ok && drv_.read(kPUid2, u[2]) == DErr::Ok)
    reply(out, "motor.uid=%08lX%08lX%08lX", static_cast<unsigned long>(u[0]), static_cast<unsigned long>(u[1]),
          static_cast<unsigned long>(u[2]));
  else reply(out, "motor.uid=n/a");
  reply(out, "note=registers 0x7060+ exist only in firmware V3+; 'n/a' or 0 may mean an older firmware");
  ok(out);
}

void Controller::cmdStatus(LineSink& out) {
  reply(out, "host.link=%s host.output=%s host.mode=%s", linkName(s_.link), outName(s_.output), modeName(s_.mode));
  hostSupply(out, false);
  StatusInfo st;
  bool fresh = false;
  DErr e = getStatus(st, fresh, &out);
  if (e != DErr::Ok) {
    s_.failStreak++;
    linkFail(out, "STATUS", e);
    return;
  }
  char fl[72];
  faultDesc(st.fault, fresh, s_.faultKnown, fl, sizeof fl);
  bool on = false;
  MotorMode m = MotorMode::Unknown;
  if (readOutput(on) == DErr::Ok) s_.output = on ? Output::On : Output::Off;
  if (readMode(m) == DErr::Ok) s_.mode = m;
  reply(out, "link=UP output=%s mode=%s state=%s fault=%s motor_fw=%s", outName(s_.output), modeName(s_.mode),
        fresh ? stateName(st.state) : "n/a", fl, s_.legacyFw ? "legacy(<V3)" : "V3+");
  int32_t v;
  if (drv_.read(kPSpeed, v) == DErr::Ok) reply(out, "speed.target_rpm=%s", Cs(v).b);
  if (drv_.read(kPActSpeed, v) == DErr::Ok) reply(out, "speed.actual_rpm=%s", Cs(v).b);
  if (drv_.read(kPPosition, v) == DErr::Ok) reply(out, "position.target_deg=%s", Cs(v).b);
  if (drv_.read(kPActPosition, v) == DErr::Ok) {
    reply(out, "position.actual_deg=%s", Cs(v).b);
    positionLines(out, "position.actual", v);
  }
  if (s_.zeroValid) reply(out, "zero.valid=yes zero.abs_deg=%s", Cs(s_.zeroAbs).b);
  else reply(out, "zero.valid=no zero.reason=%s", s_.zeroReason);
  if (drv_.read(kPCurrent, v) == DErr::Ok) reply(out, "current.target_mA=%s", Cs(v).b);
  if (drv_.read(kPActCurrent, v) == DErr::Ok) reply(out, "current.actual_mA=%s", Cs(v).b);
  if (drv_.read(kPVin, v) == DErr::Ok)
    reply(out, "vin_V=%s vin_in_range=%s", Cs(v).b, (v >= kVinMinCenti && v <= kVinMaxCenti) ? "yes" : "NO(6-16V)");
  if (drv_.read(kPTemp, v) == DErr::Ok) reply(out, "temp_C=%ld", static_cast<long>(v));
  reply(out, "limits.speed_rpm=%s limits.current_mA=%s limits.position_deg=%s..%s", Cs(s_.limits.speedMax).b,
        Cs(s_.limits.currentMax).b, Cs(s_.limits.posMin).b, Cs(s_.limits.posMax).b);
  reply(out, "monitor_ms=%lu watchdog_ms=%lu", static_cast<unsigned long>(s_.monitorMs),
        static_cast<unsigned long>(s_.watchdogMs));
  ok(out);
}

void Controller::cmdMode(const Command& c, LineSink& out) {
  if (!c.hasValue) {
    MotorMode m;
    DErr e = readMode(m);
    if (e != DErr::Ok) return linkFail(out, "MODE", e);
    s_.mode = m;
    reply(out, "mode=%s", modeName(m));
    ok(out);
    return;
  }
  bool on = true;
  DErr e = readOutput(on);
  if (e != DErr::Ok) return linkFail(out, "MODE (cannot confirm output is disabled)", e);
  if (on) {
    s_.output = Output::On;
    error(out, "STATE", "output is enabled; send DISABLE before changing mode");
    return;
  }
  s_.output = Output::Off;
  e = writeV(kPMode, static_cast<int32_t>(c.mode), 0);
  if (e != DErr::Ok) return linkFail(out, "MODE", e);
  s_.mode = c.mode;
  e = neutralize(c.mode, &out);  // descarta setpoints herdados do modo/sessão anterior
  if (e != DErr::Ok) return linkFail(out, "MODE (neutral setpoint)", e);
  reply(out, "mode=%s output=OFF setpoints=neutral (speed 0, current 0, position = actual)", modeName(c.mode));
  if (c.mode == MotorMode::Encoder)
    reply(out, "warn=ENCODER is the internal haptic (detent) mode: torque appears once ENABLED (bench 2026-12-28: none while OFF)");
  if (c.mode == MotorMode::Position)
    reply(out, "warn=POSITION mode has no speed limit in the motor: moves as fast as the current limit allows (%s mA). Use small steps or lower LIMIT CURRENT",
          Cs(s_.limits.currentMax).b);
  ok(out);
}

void Controller::cmdSetpoint(const Command& c, LineSink& out) {
  const bool isSpeed = c.cmd == Cmd::Speed, isPos = c.cmd == Cmd::Position;
  const MotorMode need = isSpeed ? MotorMode::Speed : (isPos ? MotorMode::Position : MotorMode::Current);
  const uint16_t tgtIdx = isSpeed ? kPSpeed : (isPos ? kPPosition : kPCurrent);
  const uint16_t actIdx = isSpeed ? kPActSpeed : (isPos ? kPActPosition : kPActCurrent);
  const char* unit = isSpeed ? "rpm" : (isPos ? "deg" : "mA");
  const char* name = isSpeed ? "speed" : (isPos ? "position" : "current");

  if (!c.hasValue) {  // consulta
    int32_t t, a;
    DErr e = drv_.read(tgtIdx, t);
    if (e == DErr::Ok) e = drv_.read(actIdx, a);
    if (e != DErr::Ok) return linkFail(out, name, e);
    reply(out, "%s.target_%s=%s %s.actual_%s=%s", name, unit, Cs(t).b, name, unit, Cs(a).b);
    if (isPos) positionLines(out, "position.actual", a);
    ok(out);
    return;
  }
  // escrita: exige saída habilitada e modo correspondente
  if (s_.output != Output::On) {
    error(out, "STATE", "output is %s; send ENABLE first (setpoints are only accepted while enabled)", outName(s_.output));
    return;
  }
  if (s_.mode != need) {
    error(out, "STATE", "mode is %s; %s needs MODE %s (DISABLE first)", modeName(s_.mode), name, modeName(need));
    return;
  }
  const int32_t v = c.v1;
  if (isSpeed && absCenti(v) > s_.limits.speedMax) {
    error(out, "RANGE", "|speed| %s rpm exceeds limit %s rpm (see LIMIT)", Cs(absCenti(v)).b, Cs(s_.limits.speedMax).b);
    return;
  }
  if (isPos && (v < s_.limits.posMin || v > s_.limits.posMax)) {
    error(out, "RANGE", "position %s deg outside %s..%s deg (see LIMIT)", Cs(v).b, Cs(s_.limits.posMin).b, Cs(s_.limits.posMax).b);
    return;
  }
  if (!isSpeed && !isPos && absCenti(v) > s_.limits.currentMax) {
    error(out, "RANGE", "|current| %s mA exceeds limit %s mA (see LIMIT)", Cs(absCenti(v)).b, Cs(s_.limits.currentMax).b);
    return;
  }
  DErr e = writeV(tgtIdx, v);
  if (e != DErr::Ok) {
    if (e != DErr::Mismatch) s_.output = Output::Unknown;  // sem resposta: estado real incerto
    return linkFail(out, name, e);
  }
  if (isSpeed) s_.speedTarget = v;
  else if (isPos) s_.posTarget = v;
  else s_.curTarget = v;
  reply(out, "%s.target_%s=%s", name, unit, Cs(v).b);
  ok(out);
}

void Controller::cmdEncoder(const Command& c, LineSink& out) {
  if (c.sub == Sub::Set) {
    bool on = true;
    DErr e = readOutput(on);
    if (e != DErr::Ok) return linkFail(out, "ENCODER SET", e);
    if (on) return error(out, "STATE", "ENCODER SET requires output disabled");
    MotorMode m;
    e = readMode(m);
    if (e != DErr::Ok) return linkFail(out, "ENCODER SET", e);
    if (m != MotorMode::Encoder) return error(out, "STATE", "mode is %s; ENCODER SET needs MODE ENCODER", modeName(m));
    e = writeV(kPEncoder, c.v1, 0);
    if (e != DErr::Ok) return linkFail(out, "ENCODER SET", e);
    reply(out, "encoder_counts=%ld", static_cast<long>(c.v1));
    ok(out);
    return;
  }
  int32_t v;
  DErr e = drv_.read(kPEncoder, v);
  if (e != DErr::Ok) return linkFail(out, "ENCODER", e);
  // 0x7033 é o índice de detente do modo háptico (current_position do SmartKnob, firmware V2 e V4),
  // não um ângulo. Código: 8,2258 graus por detente (~43,8 por volta). Bancada 2026-12-28: 220 em ~5 voltas (~44).
  reply(out, "encoder_counts=%ld (detent index of the internal haptic mode, valid only in MODE ENCODER)", static_cast<long>(v));
  reply(out, "note=8.2258 deg/detent, ~43.8 per rev (fw code; bench 2026-12-28: 220 in ~5 rev); not an angle sensor, use POSITION readback");
  ok(out);
}

void Controller::cmdEnable(LineSink& out) {
  StatusInfo st;
  bool fresh = false;
  DErr e = getStatus(st, fresh, &out);
  if (e != DErr::Ok) return linkFail(out, "ENABLE", e);
  // Firmware legado: sem bits de falha atuais; a resposta ao próprio ENABLE é verificada abaixo.
  if ((fresh || s_.faultKnown) && (st.fault || (fresh && st.state == 2))) {
    char fl[72];
    faultDesc(st.fault, fresh, s_.faultKnown, fl, sizeof fl);
    return error(out, "FAULT", "motor reports state=%s fault=%s; see ERRORS, fix cause, CLEAR", stateName(st.state), fl);
  }
  bool on = true;
  e = readOutput(on);
  if (e != DErr::Ok) return linkFail(out, "ENABLE", e);
  if (on) {
    s_.output = Output::On;
    reply(out, "output=ON (already enabled; setpoints left unchanged)");
    ok(out);
    return;
  }
  MotorMode m;
  e = readMode(m);
  if (e != DErr::Ok) return linkFail(out, "ENABLE", e);
  if (m == MotorMode::Unknown) return error(out, "STATE", "motor reports an invalid mode; send MODE <mode> first");
  s_.mode = m;
  if (m == MotorMode::Position) {
    int32_t pos;
    e = drv_.read(kPActPosition, pos);
    if (e != DErr::Ok) return linkFail(out, "ENABLE", e);
    if (pos < s_.limits.posMin || pos > s_.limits.posMax)
      return error(out, "RANGE", "actual position %s deg is outside limits %s..%s deg; adjust LIMIT POSITION", Cs(pos).b,
                   Cs(s_.limits.posMin).b, Cs(s_.limits.posMax).b);
  }
  e = neutralize(m, &out);  // ENABLE nunca gera movimento por si só
  if (e != DErr::Ok) return linkFail(out, "ENABLE (neutral setpoint)", e);
  if (s_.fault) {  // bits vindos das respostas às escritas de neutralização (único meio no firmware legado)
    char fl[72];
    faultDesc(s_.fault, false, true, fl, sizeof fl);
    return error(out, "FAULT", "motor reports fault=%s; ENABLE not sent. See ERRORS, fix cause, CLEAR", fl);
  }
  e = drv_.setOutput(true, &st);
  if (e != DErr::Ok) {
    disableConfirmed(&out, false);  // sem resposta ao ENABLE: o motor pode ter habilitado; recuar
    s_.output = Output::Unknown;
    return linkFail(out, "ENABLE", e);
  }
  noteStatus(st);
  e = readOutput(on);
  if (e != DErr::Ok || !on || st.fault || st.state == 2) {
    disableConfirmed(&out, false);
    return error(out, "FAULT", "motor did not enter a clean enabled state (state=%s); output forced OFF", stateName(st.state));
  }
  s_.output = Output::On;
  reply(out, "output=ON mode=%s setpoints=neutral limits: current<=%s mA", modeName(m), Cs(s_.limits.currentMax).b);
  if (m == MotorMode::Encoder) reply(out, "warn=ENCODER (haptic) mode applies detent torque while enabled");
  if (m == MotorMode::Position)
    reply(out, "warn=POSITION moves at full speed for the current limit (%s mA); speed limit does not apply", Cs(s_.limits.currentMax).b);
  ok(out);
}

void Controller::cmdDisable(LineSink& out) {
  if (disableConfirmed(&out, true)) {
    reply(out, "output=OFF");
    ok(out);
  } else {
    error(out, "LINK",
          "DISABLE NOT CONFIRMED. The motor may still be enabled. Remove power or use the device button; "
          "a CAN command cannot be delivered if the bus is down");
  }
}

void Controller::cmdMonitor(const Command& c, LineSink& out) {
  s_.monitorMs = (c.sub == Sub::Off) ? 0 : c.u;
  nextMonitorMs_ = 0;
  if (s_.monitorMs) {
    reply(out, "monitor_ms=%lu", static_cast<unsigned long>(s_.monitorMs));
    reply(out, "# M t_ms mode output speed_rpm position_deg current_mA vin_V temp_C fault_bits");
  } else {
    reply(out, "monitor=OFF");
  }
  ok(out);
}

// Janela de posição em coordenadas absolutas (sempre o que fica guardado). Valida ordem e tetos.
bool Controller::setPositionWindow(int32_t lo, int32_t hi, LineSink& out) {
  if (lo >= hi) {
    error(out, "RANGE", "need min < max; requested %s..%s deg", Cs(lo).b, Cs(hi).b);
    return false;
  }
  if (lo < kCeilingLimits.posMin || hi > kCeilingLimits.posMax) {
    error(out, "RANGE", "limits must be representable: %s..%s deg (absolute)", Cs(kCeilingLimits.posMin).b,
          Cs(kCeilingLimits.posMax).b);
    return false;
  }
  const int64_t width = static_cast<int64_t>(hi) - lo;  // 64 bits: sem overflow
  if (width > kMaxWindowWidth) {
    char w[16];
    formatCenti(w, sizeof w, static_cast<int32_t>(kMaxWindowWidth));
    error(out, "RANGE", "window width %s deg exceeds max %s deg", width > kCentiMax ? ">21000000" : Cs(static_cast<int32_t>(width)).b, w);
    return false;
  }
  s_.limits.posMin = lo;
  s_.limits.posMax = hi;
  return true;
}

void Controller::cmdLimit(const Command& c, LineSink& out) {
  if (!c.hasValue) {
    reply(out, "limits.speed_rpm=%s limits.current_mA=%s limits.position_deg=%s..%s", Cs(s_.limits.speedMax).b,
          Cs(s_.limits.currentMax).b, Cs(s_.limits.posMin).b, Cs(s_.limits.posMax).b);
    int32_t rlo, rhi;
    if (s_.zeroValid && absToRel(s_.zeroAbs, s_.limits.posMin, rlo) && absToRel(s_.zeroAbs, s_.limits.posMax, rhi))
      reply(out, "limits.position_rel_deg=%s..%s (zero at abs %s)", Cs(rlo).b, Cs(rhi).b, Cs(s_.zeroAbs).b);
    reply(out, "ceilings.speed_rpm=%s ceilings.current_mA=%s ceilings.window_width_deg=%s position.representable_deg=%s..%s (compile-time)",
          Cs(kCeilingLimits.speedMax).b, Cs(kCeilingLimits.currentMax).b, Cs(static_cast<int32_t>(kMaxWindowWidth)).b,
          Cs(kCeilingLimits.posMin).b, Cs(kCeilingLimits.posMax).b);
    ok(out);
    return;
  }
  if (s_.output != Output::Off) return error(out, "STATE", "LIMIT changes require output OFF (send DISABLE)");
  if (c.sub == Sub::Current) {
    if (c.v1 <= 0 || c.v1 > kCeilingLimits.currentMax)
      return error(out, "RANGE", "current limit must be >0 and <= %s mA", Cs(kCeilingLimits.currentMax).b);
    s_.limits.currentMax = c.v1;
  } else if (c.sub == Sub::Speed) {
    if (c.v1 <= 0 || c.v1 > kCeilingLimits.speedMax)
      return error(out, "RANGE", "speed limit must be >0 and <= %s rpm", Cs(kCeilingLimits.speedMax).b);
    s_.limits.speedMax = c.v1;
  } else if (c.sub == Sub::Position) {
    if (!setPositionWindow(c.v1, c.v2, out)) return;
  } else {
    // RPOS e CENTER: definidos em relação ao zero, convertidos UMA vez e guardados em absoluto.
    if (!s_.zeroValid) return error(out, "NO_ZERO", "no valid position reference (%s); send ZERO first", s_.zeroReason);
    int32_t lo, hi;
    if (c.sub == Sub::Center) {
      if (c.v1 <= 0) return error(out, "RANGE", "half width must be > 0");
      if (!relToAbs(s_.zeroAbs, -c.v1, lo) || !relToAbs(s_.zeroAbs, c.v1, hi))
        return error(out, "RANGE", "window not representable around zero %s", Cs(s_.zeroAbs).b);
    } else {
      if (!relToAbs(s_.zeroAbs, c.v1, lo) || !relToAbs(s_.zeroAbs, c.v2, hi))
        return error(out, "RANGE", "relative limits not representable around zero %s", Cs(s_.zeroAbs).b);
    }
    if (!setPositionWindow(lo, hi, out)) return;
    int32_t rlo, rhi;
    absToRel(s_.zeroAbs, lo, rlo);
    absToRel(s_.zeroAbs, hi, rhi);
    reply(out, "limits.position_rel_deg=%s..%s (zero at abs %s)", Cs(rlo).b, Cs(rhi).b, Cs(s_.zeroAbs).b);
  }
  reply(out, "limits.speed_rpm=%s limits.current_mA=%s limits.position_deg=%s..%s (applied at next ENABLE)",
        Cs(s_.limits.speedMax).b, Cs(s_.limits.currentMax).b, Cs(s_.limits.posMin).b, Cs(s_.limits.posMax).b);
  ok(out);
}

void Controller::cmdPid(const Command& c, LineSink& out) {
  struct G { const char* name; uint16_t kp, ki, kd; };
  static const G speed = {"speed", kPSpeedKp, kPSpeedKi, kPSpeedKd};
  static const G pos = {"position", kPPositionKp, kPPositionKi, kPPositionKd};
  const G* groups[2] = {nullptr, nullptr};
  if (c.sub == Sub::Speed) groups[0] = &speed;
  else if (c.sub == Sub::Position) groups[0] = &pos;
  else { groups[0] = &speed; groups[1] = &pos; }
  for (const G* g : groups) {
    if (!g) continue;
    int32_t kp, ki, kd;
    DErr e = drv_.read(g->kp, kp);
    if (e == DErr::Ok) e = drv_.read(g->ki, ki);
    if (e == DErr::Ok) e = drv_.read(g->kd, kd);
    if (e != DErr::Ok) return linkFail(out, "PID", e);
    // Escalas do protocolo: Kp = raw/100000, Ki = raw/10000000, Kd = raw/100000 (uint32).
    reply(out, "pid.%s kp=%.5f ki=%.7f kd=%.5f raw=%lu,%lu,%lu", g->name, static_cast<uint32_t>(kp) / 100000.0,
          static_cast<uint32_t>(ki) / 10000000.0, static_cast<uint32_t>(kd) / 100000.0, static_cast<unsigned long>(kp),
          static_cast<unsigned long>(ki), static_cast<unsigned long>(kd));
  }
  ok(out);
}

void Controller::cmdErrors(LineSink& out) {
  StatusInfo st;
  bool fresh = false;
  DErr e = getStatus(st, fresh, &out);
  if (e != DErr::Ok) return linkFail(out, "ERRORS", e);
  char fl[72];
  faultDesc(st.fault, fresh, s_.faultKnown, fl, sizeof fl);
  reply(out, "state=%s fault_bits=0x%X fault=%s", fresh ? stateName(st.state) : "n/a", st.fault, fl);
  if (s_.legacyFw) reply(out, "note=motor firmware <V3: no status query, no error-code register; faults are seen in replies to ENABLE/DISABLE/MODE/setpoints");
  int32_t v;
  if (drv_.read(kPErrorCode, v) == DErr::Ok) reply(out, "error_code=0x%02lX", static_cast<unsigned long>(v));
  if (drv_.read(kPStallProtect, v) == DErr::Ok) reply(out, "stall_protection=%s", v ? "ON" : "OFF");
  if (drv_.read(kPRangeProtect, v) == DErr::Ok) reply(out, "range_protection=%s", v ? "ON" : "OFF");
  if (st.fault) reply(out, "hint=remove the cause, then CLEAR (releases stall lock; output stays OFF)");
  ok(out);
}

void Controller::cmdClear(LineSink& out) {
  StatusInfo st;
  DErr e = drv_.clearStall(&st);
  if (e != DErr::Ok) return linkFail(out, "CLEAR", e);
  noteStatus(st);
  reply(out, "stall lock release requested; output unchanged (not re-enabled)");
  ok(out);
}

void Controller::cmdCan(LineSink& out) {
  BusDiag d;
  bus_.diag(d);
  reply(out, "twai.state=%s bitrate=%lu", d.state, static_cast<unsigned long>(d.bitrate));
  reply(out, "twai.tx_err=%lu rx_err=%lu tx_failed=%lu rx_missed=%lu rx_overrun=%lu arb_lost=%lu bus_errors=%lu",
        (unsigned long)d.txErrCounter, (unsigned long)d.rxErrCounter, (unsigned long)d.txFailed,
        (unsigned long)d.rxMissed, (unsigned long)d.rxOverrun, (unsigned long)d.arbLost, (unsigned long)d.busErrors);
  reply(out, "twai.queue_tx=%lu queue_rx=%lu", (unsigned long)d.msgsToTx, (unsigned long)d.msgsToRx);
  reply(out, "host.frames_tx=%lu frames_rx=%lu timeouts=%lu restarts=%lu", (unsigned long)d.framesTx,
        (unsigned long)d.framesRx, (unsigned long)d.timeouts, (unsigned long)d.restarts);
  reply(out, "link=%s fail_streak=%lu last_ok_ms=%lu", linkName(s_.link), (unsigned long)s_.failStreak,
        (unsigned long)s_.lastOkMs);
  ok(out);
}

void Controller::cmdPing(LineSink& out) {
  uint32_t t0 = bus_.nowUs();
  DErr e = drv_.ping();
  uint32_t dt = bus_.nowUs() - t0;
  if (e != DErr::Ok) return linkFail(out, "PING", e);
  s_.link = Link::Up;
  reply(out, "ping target=0x%02X ok rtt_us=%lu", drv_.target(), static_cast<unsigned long>(dt));
  ok(out);
}

void Controller::cmdTarget(const Command& c, LineSink& out) {
  if (!c.hasValue) {
    reply(out, "target=0x%02X", drv_.target());
    ok(out);
    return;
  }
  if (c.u == kDiscoveryReplyLow || c.u == 0xFF || c.u == kHostId)
    return error(out, "RANGE", "0x%02lX is reserved (host 0x%02X, discovery 0xFE, 0xFF)", (unsigned long)c.u, kHostId);
  if (s_.output == Output::On) return error(out, "STATE", "output is enabled; DISABLE before changing TARGET");
  drv_.setTarget(static_cast<uint8_t>(c.u));
  invalidateZero(&out, "target changed");
  s_.target = drv_.target();
  s_.link = Link::Unknown;
  s_.output = Output::Unknown;
  s_.mode = MotorMode::Unknown;
  s_.legacyFw = false;
  s_.faultKnown = false;
  reply(out, "target=0x%02X (host-side only; the motor's own CAN ID is not changed). Run PING.", drv_.target());
  ok(out);
}

void Controller::cmdWatchdog(const Command& c, LineSink& out) {
  if (c.hasValue) s_.watchdogMs = (c.sub == Sub::Off) ? 0 : c.u;
  if (s_.watchdogMs)
    reply(out, "watchdog_ms=%lu (output is disabled after this long without any operator command)",
          static_cast<unsigned long>(s_.watchdogMs));
  else reply(out, "watchdog=OFF");
  ok(out);
}

void Controller::cmdTrace(const Command& c, LineSink& out) {
  if (c.hasValue) bus_.setTrace(c.sub == Sub::On);
  reply(out, "trace=%s (T> = sent, R< = received; '+' matched, '-' ignored, '~' stale)", bus_.trace() ? "ON" : "OFF");
  ok(out);
}

// ---------------------------------------------------------------- Missão 002A: referência relativa

void Controller::invalidateZero(LineSink* out, const char* reason) {
  if (!s_.zeroValid) return;
  s_.zeroValid = false;
  snprintf(s_.zeroReason, sizeof s_.zeroReason, "%s", reason);
  if (out) event(*out, "ZERO_INVALIDATED %s (reference removed; limits unchanged, absolute)", reason);
}

// Linhas de posição: absoluta, voltas + residual e, com referência válida, relativa.
void Controller::positionLines(LineSink& out, const char* prefix, int32_t absC) {
  int32_t turns, resid, rel;
  turnsResidual(absC, turns, resid);
  if (s_.zeroValid && absToRel(s_.zeroAbs, absC, rel))
    reply(out, "%s_abs_deg=%s %s_turns=%ld %s_residual_deg=%s %s_rel_deg=%s", prefix, Cs(absC).b, prefix,
          static_cast<long>(turns), prefix, Cs(resid).b, prefix, Cs(rel).b);
  else
    reply(out, "%s_abs_deg=%s %s_turns=%ld %s_residual_deg=%s %s_rel_deg=n/a", prefix, Cs(absC).b, prefix,
          static_cast<long>(turns), prefix, Cs(resid).b, prefix);
}

void Controller::cmdZero(const Command& c, LineSink& out) {
  if (c.sub == Sub::Status) {
    if (s_.zeroValid) reply(out, "zero.valid=yes zero.abs_deg=%s", Cs(s_.zeroAbs).b);
    else reply(out, "zero.valid=no zero.reason=%s", s_.zeroReason);
    int32_t pos;
    if (s_.link == Link::Up && drv_.read(kPActPosition, pos) == DErr::Ok) positionLines(out, "position.actual", pos);
    else reply(out, "position.actual=n/a");
    ok(out);
    return;
  }
  // ZERO e ZERO CLEAR: saída OFF confirmada por leitura e enlace ativo.
  if (s_.link != Link::Up) return error(out, "LINK", "ZERO needs an active link (link is %s)", linkName(s_.link));
  bool on = true;
  DErr e = readOutput(on);
  if (e != DErr::Ok) return linkFail(out, "ZERO (cannot confirm output is OFF)", e);
  if (on) {
    s_.output = Output::On;
    return error(out, "STATE", "output is enabled; send DISABLE before ZERO / ZERO CLEAR");
  }
  s_.output = Output::Off;
  if (c.sub == Sub::Clear) {
    const bool had = s_.zeroValid;
    s_.zeroValid = false;
    snprintf(s_.zeroReason, sizeof s_.zeroReason, "cleared");
    reply(out, "zero.valid=no (%s); limits unchanged (absolute)", had ? "removed" : "was not set");
    ok(out);
    return;
  }
  // Define: posição medida agora (leitura nova, não a telemetria em cache). Nenhuma escrita no motor.
  int32_t pos;
  e = drv_.read(kPActPosition, pos);
  if (e != DErr::Ok) return linkFail(out, "ZERO (position readback)", e);
  s_.zeroAbs = pos;
  s_.zeroValid = true;
  s_.zeroReason[0] = '\0';
  reply(out, "zero.valid=yes zero.abs_deg=%s (host-only reference; motor target and limits unchanged)", Cs(pos).b);
  int32_t rlo, rhi;
  if (absToRel(pos, s_.limits.posMin, rlo) && absToRel(pos, s_.limits.posMax, rhi))
    reply(out, "limits.position_deg=%s..%s abs = %s..%s rel", Cs(s_.limits.posMin).b, Cs(s_.limits.posMax).b, Cs(rlo).b,
          Cs(rhi).b);
  ok(out);
}

void Controller::cmdRPos(const Command& c, LineSink& out) {
  if (!s_.zeroValid) return error(out, "NO_ZERO", "no valid position reference (%s); send ZERO first", s_.zeroReason);
  if (!c.hasValue) {
    int32_t t, a, rt, ra;
    DErr e = drv_.read(kPPosition, t);
    if (e == DErr::Ok) e = drv_.read(kPActPosition, a);
    if (e != DErr::Ok) return linkFail(out, "RPOS", e);
    if (!absToRel(s_.zeroAbs, t, rt) || !absToRel(s_.zeroAbs, a, ra)) return error(out, "RANGE", "relative value not representable");
    reply(out, "rpos.target_rel_deg=%s rpos.actual_rel_deg=%s zero.abs_deg=%s", Cs(rt).b, Cs(ra).b, Cs(s_.zeroAbs).b);
    ok(out);
    return;
  }
  int32_t absTarget;
  if (!relToAbs(s_.zeroAbs, c.v1, absTarget)) return error(out, "RANGE", "relative target not representable");
  reply(out, "rpos.target_rel_deg=%s -> abs %s (zero %s)", Cs(c.v1).b, Cs(absTarget).b, Cs(s_.zeroAbs).b);
  Command a = c;
  a.cmd = Cmd::Position;
  a.v1 = absTarget;
  cmdSetpoint(a, out);  // mesmas regras do POSITION absoluto (saída ON, modo, janela absoluta)
}

void Controller::cmdRead(const Command& c, LineSink& out) {
  int32_t v;
  DErr e = drv_.read(static_cast<uint16_t>(c.u), v);
  if (e != DErr::Ok) return linkFail(out, "READ", e);
  reply(out, "param.0x%04lX=%ld (raw, read-only diagnostic)", static_cast<unsigned long>(c.u), static_cast<long>(v));
  ok(out);
}

void Controller::cmdBitrate(const Command& c, LineSink& out) {
  if (!c.hasValue) {
    reply(out, "host.bitrate=%lu (motor options: 1000000, 500000, 125000)", (unsigned long)bus_.bitrate());
    ok(out);
    return;
  }
  if (s_.output == Output::On) return error(out, "STATE", "output is enabled; DISABLE before changing BITRATE");
  const uint32_t original = bus_.bitrate();
  if (c.sub == Sub::Scan) {
    static const uint32_t rates[] = {1000000, 500000, 125000};
    for (uint32_t r : rates) {
      if (!bus_.setBitrate(r)) continue;
      if (r != original) invalidateZero(&out, "bitrate changed");
      if (drv_.ping() == DErr::Ok) {
        s_.link = Link::Up;
        reply(out, "found motor 0x%02X at %lu bit/s (host bitrate set to it; motor unchanged)", drv_.target(),
              (unsigned long)r);
        ok(out);
        return;
      }
    }
    bus_.setBitrate(original);
    return error(out, "LINK", "no response at 1000000/500000/125000; host bitrate restored to %lu", (unsigned long)original);
  }
  if (!bitrateAllowed(c.u)) return error(out, "RANGE", "bitrate must be 1000000, 500000 or 125000");
  if (!bus_.setBitrate(c.u)) return error(out, "INTERNAL", "cannot reconfigure TWAI driver");
  if (c.u != original) invalidateZero(&out, "bitrate changed");
  reply(out, "host.bitrate=%lu (the motor's bitrate is not changed by this command)", (unsigned long)c.u);
  if (drv_.ping() == DErr::Ok) {
    s_.link = Link::Up;
    reply(out, "ping ok");
  } else {
    reply(out, "ping no response at this bitrate");
  }
  ok(out);
}

// ---------------------------------------------------------------- periódico

uint32_t Controller::suggestedPollWaitMs() const {
  uint32_t w = kTeleMs < kPollMs ? kTeleMs : kPollMs;
  if (s_.monitorMs && s_.monitorMs < w) w = s_.monitorMs;
  return w;
}

void Controller::boot(LineSink& out) {
  hostSupply(out, true);
  if (drv_.ping() != DErr::Ok) {
    s_.link = Link::Unknown;
    event(out, "BOOT motor 0x%02X not responding at %lu bit/s; output state unknown (motor boots with output off, unverified)",
          drv_.target(), (unsigned long)bus_.bitrate());
    return;
  }
  bool on = false;
  if (readOutput(on) != DErr::Ok) {
    event(out, "BOOT motor responds to discovery but output state unreadable");
    return;
  }
  s_.link = Link::Up;
  if (on) {
    bool good = disableConfirmed(&out, false);
    event(out, "BOOT motor output was ON (left by an earlier session); sent DISABLE -> %s", good ? "OFF confirmed" : "NOT confirmed");
  } else {
    s_.output = Output::Off;
    event(out, "BOOT motor 0x%02X link UP, output OFF (confirmed)", drv_.target());
  }
  StatusInfo st;
  bool fresh = false;
  getStatus(st, fresh, &out);
  syncTargets();
  bumpRev();
}

void Controller::healthCheck(LineSink& out) {
  // Capturar antes de getStatus(), que atualiza enlace e modo.
  const bool wasLost = (s_.link == Link::Lost);
  const bool first = (s_.link == Link::Unknown);
  const MotorMode prevMode = s_.mode;
  StatusInfo st;
  bool fresh = false;
  DErr e = getStatus(st, fresh, &out);
  bool on = false;
  if (e == DErr::Ok) e = readOutput(on);
  if (e != DErr::Ok) {
    s_.failStreak++;
    if (s_.failStreak >= (uint32_t)kLostAfterFailures && s_.link != Link::Lost) {
      bool wasOn = s_.output == Output::On;
      s_.link = Link::Lost;
      invalidateZero(&out, "link lost");
      if (wasOn || s_.output == Output::Unknown) s_.output = Output::Unknown;
      event(out, "LINK_LOST no reply from 0x%02X; host cannot confirm output state. Trying DISABLE (may not arrive)", drv_.target());
      StatusInfo tmp;
      drv_.setOutput(false, &tmp);
    }
    return;
  }
  if (wasLost || first) syncTargets();
  if (wasLost) {
    event(out, "LINK_RESTORED");
    if (on) {
      bool good = disableConfirmed(&out, false);
      event(out, "OUTPUT_FORCED_OFF after link loss (%s)", good ? "confirmed" : "NOT confirmed");
      return;
    }
    s_.output = Output::Off;
  } else if (first) {
    event(out, "LINK_UP");
  }
  // Firmware legado: com a saída ON, regravar o limite de corrente (mesmo valor, RAM) devolve um quadro de status
  // com os bits de falha atuais. É a única forma de ver um stall com o motor rodando (sem 0x02 na V2).
  if (s_.legacyFw && s_.output == Output::On) {
    StatusInfo hb;
    if (drv_.writeForStatus(kPSpdMaxCurrent, s_.limits.currentMax, hb) == DErr::Ok) {
      noteStatus(hb);
      st.fault = hb.fault;
      st.state = hb.state;
    }
  }
  const Output believed = s_.output;
  if (believed == Output::On && !on) {
    s_.output = Output::Off;
    event(out, "OUTPUT_OFF_BY_DEVICE state=%s fault=0x%X (protection or local button)", stateName(st.state), st.fault);
  } else if (believed != Output::On && on) {
    bool good = disableConfirmed(&out, false);
    event(out, "UNEXPECTED_OUTPUT_ON (not commanded by this host); sent DISABLE -> %s", good ? "OFF confirmed" : "NOT confirmed");
  } else if (believed == Output::Unknown) {
    s_.output = on ? Output::On : Output::Off;
  }
  if (s_.output == Output::On && prevMode != MotorMode::Unknown && s_.mode != prevMode) {
    bool good = disableConfirmed(&out, false);
    event(out, "MODE_CHANGED_ON_DEVICE %s->%s while enabled; sent DISABLE -> %s", modeName(prevMode), modeName(s_.mode),
          good ? "OFF confirmed" : "NOT confirmed");
  }
  if (st.fault && s_.output == Output::On) {
    char fl[48];
    faultList(st.fault, fl, sizeof fl);
    bool good = disableConfirmed(&out, false);
    event(out, "FAULT %s while enabled; sent DISABLE -> %s", fl, good ? "OFF confirmed" : "NOT confirmed");
  }
  const bool vinBad = st.vinV > 16 || (st.vinV < 6 && st.vinV >= 0 && st.vinV != 0);
  if (vinBad && !vinWarned_) {
    event(out, "VIN_OUT_OF_RANGE %d V (RollerCAN accepts 6-16 V; status frame has 1 V resolution)", st.vinV);
    vinWarned_ = true;
  } else if (!vinBad) {
    vinWarned_ = false;
  }
}

void Controller::monitorLine(LineSink& out) {
  int32_t sp, po, cu, vi, te;
  if (drv_.read(kPActSpeed, sp) != DErr::Ok || drv_.read(kPActPosition, po) != DErr::Ok ||
      drv_.read(kPActCurrent, cu) != DErr::Ok || drv_.read(kPVin, vi) != DErr::Ok || drv_.read(kPTemp, te) != DErr::Ok)
    return;
  reply(out, "M %lu %s %s %s %s %s %s %ld 0x%X", (unsigned long)bus_.nowMs(), modeName(s_.mode), outName(s_.output),
        Cs(sp).b, Cs(po).b, Cs(cu).b, Cs(vi).b, (long)te, s_.fault);
}

void Controller::bumpRev() {
  ControlSig n{};
  n.link = static_cast<uint8_t>(s_.link);
  n.output = static_cast<uint8_t>(s_.output);
  n.mode = static_cast<uint8_t>(s_.mode);
  n.target = drv_.target();
  n.speedTarget = s_.speedTarget;
  n.posTarget = s_.posTarget;
  n.curTarget = s_.curTarget;
  n.limits = s_.limits;
  n.zeroValid = s_.zeroValid ? 1 : 0;
  n.zeroAbs = s_.zeroValid ? s_.zeroAbs : 0;
  if (memcmp(&n, &sig_, sizeof n) != 0) {
    sig_ = n;
    s_.rev++;
  }
}

// Telemetria para o estado compartilhado. Leituras 0x11 somente (sem escrita). A interface local desenha a
// partir daqui, sem consultas próprias.
void Controller::acquireTelemetry() {
  Snapshot::Telemetry t = s_.tele;
  int32_t v;
  bool ok = true;
  if ((ok = (drv_.read(kPActSpeed, v) == DErr::Ok))) t.speed = v;
  if (ok && (ok = (drv_.read(kPActPosition, v) == DErr::Ok))) t.pos = v;
  if (ok && (ok = (drv_.read(kPActCurrent, v) == DErr::Ok))) t.current = v;
  if (ok && (ok = (drv_.read(kPVin, v) == DErr::Ok))) t.vin = v;
  if (ok && (ok = (drv_.read(kPTemp, v) == DErr::Ok))) t.temp = v;
  t.encoderValid = false;
  if (ok && s_.mode == MotorMode::Encoder && drv_.read(kPEncoder, v) == DErr::Ok) {
    t.encoder = v;
    t.encoderValid = true;
  }
  if (ok) {
    t.valid = true;
    t.ms = bus_.nowMs();
  }
  s_.tele = t;  // em falha mantém valores e carimbo antigos: a interface os mostra como desatualizados
}

// Lê os alvos que estão no motor (podem ter sobrado de uma sessão anterior). Só leitura: o host passa a
// exibir o valor real em vez de presumir zero. ENABLE e MODE continuam neutralizando antes de habilitar.
void Controller::syncTargets() {
  int32_t v;
  if (drv_.read(kPSpeed, v) == DErr::Ok) s_.speedTarget = v;
  if (drv_.read(kPPosition, v) == DErr::Ok) s_.posTarget = v;
  if (drv_.read(kPCurrent, v) == DErr::Ok) s_.curTarget = v;
}

void Controller::poll(LineSink& out) {
  struct RevGuard {
    Controller* c;
    ~RevGuard() { c->bumpRev(); }
  } guard{this};
  const uint32_t now = bus_.nowMs();
  bus_.diag(s_.diag);
  if (build_.hostSupplyCentiV) s_.hostSupplyValid = build_.hostSupplyCentiV(s_.hostSupply);
  // watchdog de inatividade do operador
  if (s_.watchdogMs && s_.output == Output::On && (now - lastOpMs_) > s_.watchdogMs) {
    bool good = disableConfirmed(&out, false);
    event(out, "WATCHDOG no operator command for %lu ms; DISABLE -> %s", (unsigned long)s_.watchdogMs,
          good ? "OFF confirmed" : "NOT confirmed");
    lastOpMs_ = now;
  }
  if (s_.link == Link::Up && now >= nextTeleMs_) {
    nextTeleMs_ = now + kTeleMs;
    acquireTelemetry();
  }
  if (now < nextPollMs_) return;
  nextPollMs_ = now + (s_.link == Link::Lost ? 1000 : suggestedPollWaitMs());
  healthCheck(out);
  if (s_.monitorMs && s_.link == Link::Up && now >= nextMonitorMs_) {
    nextMonitorMs_ = now + s_.monitorMs;
    monitorLine(out);
  }
}

}  // namespace rcl
