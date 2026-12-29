// Controller: única camada que altera o estado operacional e fala com o motor.
// A CLI serial e a futura interface local (display + 3 botões, Missão 002) enviam Command a esta
// camada e leem Snapshot. Nenhuma outra camada deve chamar o driver para escrever no motor.
//
// Thread-safety: um Controller é usado por uma única tarefa (a tarefa de barramento). Outras tarefas
// enfileiram comandos (ver firmware/src/service.cpp) e leem uma cópia publicada do Snapshot.
#pragma once
#include <stdint.h>

#include "bus.h"
#include "cli_parser.h"
#include "driver.h"
#include "safety_limits.h"
#include "protocol.h"

namespace rcl {

class LineSink {
 public:
  virtual ~LineSink() {}
  virtual void line(const char* text) = 0;
};

enum class Link : uint8_t { Unknown, Up, Lost };
enum class Output : uint8_t { Off, On, Unknown };

struct Snapshot {
  Link link = Link::Unknown;
  Output output = Output::Unknown;  // crença do host; Unknown = não confirmado
  proto::MotorMode mode = proto::MotorMode::Unknown;
  uint8_t sysState = 0;  // 0 espera, 1 execução, 2 erro (último quadro de status)
  uint8_t fault = 0;     // bits 0..2
  int32_t speedTarget = 0;  // centi RPM
  int32_t posTarget = 0;    // centi graus
  int32_t curTarget = 0;    // centi mA
  Limits limits = kDefaultLimits;
  uint32_t monitorMs = 0;
  uint32_t watchdogMs = 0;
  uint8_t target = proto::kDefaultTarget;
  uint32_t lastOkMs = 0;
  uint32_t failStreak = 0;
  // Firmware do motor sem consulta de status 0x02 (anterior ao V3): estado lido por 0x11 e
  // bits de falha só a partir das respostas a comandos (ENABLE/DISABLE/escritas).
  bool legacyFw = false;
  bool faultKnown = false;  // bits de falha vieram de um quadro de status real

  // ---- Missão 002: estado compartilhado com a interface local (sem consultas CAN extras) ----
  // Revisão do estado de controle: muda quando saída, modo, alvos, limites, ID-alvo ou enlace mudam,
  // seja por comando da serial, da interface local ou por detecção no polling.
  uint32_t rev = 1;
  // Telemetria adquirida periodicamente pela tarefa de barramento. ms = instante da aquisição.
  struct Telemetry {
    bool valid = false;
    uint32_t ms = 0;
    int32_t speed = 0, pos = 0, current = 0, vin = 0;  // centi (RPM, graus, mA, V)
    int32_t temp = 0;                                    // graus C (MCU do motor)
    bool encoderValid = false;
    int32_t encoder = 0;  // índice de detente (só no modo ENCODER)
  } tele;
  bool disableUnconfirmed = false;  // último DISABLE não confirmado: operador deve cortar a energia
  uint32_t eventSeq = 0;            // incrementa a cada evento '!'
  char lastEvent[64] = {0};
  BusDiag diag{};                   // cópia periódica dos contadores do transporte
  bool hostSupplyValid = false;
  int32_t hostSupply = 0;           // centivolts (entrada do StamPLC = PWR-CAN)

  // ---- Missão 002A: referência de posição relativa (somente no host; nunca escrita no motor) ----
  bool zeroValid = false;
  int32_t zeroAbs = 0;              // centigraus absolutos (leitura de 0x7031 no momento do ZERO)
  char zeroReason[24] = "boot";     // por que não há referência válida (boot, link lost, cleared, ...)
};

struct BuildInfo {
  const char* name = "rollercan-stamplc";
  const char* version = "0.0.0";
  const char* git = "";
  int canTxPin = -1;
  int canRxPin = -1;
  // Opcional: tensão de entrada do host (StamPLC), que também alimenta o RollerCAN via PWR-CAN.
  bool (*hostSupplyCentiV)(int32_t& out) = nullptr;
  const char* uiInfo = "";  // interface local (geometria do display), para INFO
};

class Controller {
 public:
  explicit Controller(IBus& bus) : bus_(bus), drv_(bus) {}

  void setBuildInfo(const BuildInfo& b) { build_ = b; }

  // Executa um comando do operador (resultado da análise sintática, inclusive erros).
  void execute(const ParseResult& pr, LineSink& out);

  // Verificação de saúde, telemetria periódica, watchdog e detecção de perda de enlace.
  // Chamar com frequência (o próprio método limita a cadência).
  void poll(LineSink& out);

  // Sequência de partida: sonda o motor e garante saída desabilitada (ação no sentido seguro).
  void boot(LineSink& out);

  const Snapshot& snapshot() const { return s_; }
  uint32_t suggestedPollWaitMs() const;

  static constexpr uint32_t kPollMs = 250;
  static constexpr uint32_t kTeleMs = 200;
  static constexpr int kLostAfterFailures = 3;

 private:
  // comandos
  void cmdHelp(const Command&, LineSink&);
  void cmdInfo(LineSink&);
  void cmdStatus(LineSink&);
  void cmdMode(const Command&, LineSink&);
  void cmdSetpoint(const Command&, LineSink&);
  void cmdEncoder(const Command&, LineSink&);
  void cmdEnable(LineSink&);
  void cmdDisable(LineSink&);
  void cmdMonitor(const Command&, LineSink&);
  void cmdLimit(const Command&, LineSink&);
  void cmdPid(const Command&, LineSink&);
  void cmdErrors(LineSink&);
  void cmdClear(LineSink&);
  void cmdCan(LineSink&);
  void cmdBitrate(const Command&, LineSink&);
  void cmdPing(LineSink&);
  void cmdTarget(const Command&, LineSink&);
  void cmdWatchdog(const Command&, LineSink&);
  void cmdTrace(const Command&, LineSink&);
  void cmdZero(const Command&, LineSink&);
  void cmdRPos(const Command&, LineSink&);
  void cmdRead(const Command&, LineSink&);
  void invalidateZero(LineSink* out, const char* reason);
  void positionLines(LineSink& out, const char* prefix, int32_t absCenti);
  bool setPositionWindow(int32_t lo, int32_t hi, LineSink& out);

  // auxiliares
  DErr neutralize(proto::MotorMode m, LineSink* out);
  DErr getStatus(proto::StatusInfo& st, bool& fresh, LineSink* out);
  DErr writeV(uint16_t index, int32_t value, int32_t tol = 1);
  DErr readOutput(bool& on);
  DErr readMode(proto::MotorMode& m);
  bool disableConfirmed(LineSink* out, bool announce);
  void noteStatus(const proto::StatusInfo& st);
  void healthCheck(LineSink& out);
  void hostSupply(LineSink& out, bool warnOnly);
  void acquireTelemetry();
  void syncTargets();
  void bumpRev();
  void monitorLine(LineSink& out);
  void linkFail(LineSink& out, const char* what, DErr e);
  void event(LineSink& out, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
  void reply(LineSink& out, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
  void error(LineSink& out, const char* code, const char* fmt, ...) __attribute__((format(printf, 4, 5)));
  void ok(LineSink& out);

  IBus& bus_;
  RollerDriver drv_;
  Snapshot s_;
  BuildInfo build_;
  uint32_t lastOpMs_ = 0;
  uint32_t nextPollMs_ = 0;
  uint32_t nextMonitorMs_ = 0;
  bool vinWarned_ = false;
  uint32_t nextTeleMs_ = 0;
  struct ControlSig {
    uint8_t link, output, mode, target, zeroValid;
    int32_t zeroAbs;
    int32_t speedTarget, posTarget, curTarget;
    Limits limits;
  } sig_{};
};

}  // namespace rcl
