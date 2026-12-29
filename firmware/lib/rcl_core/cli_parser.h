// Análise sintática da CLI serial. Puro: só texto -> Command. Validação de faixa e de estado
// fica no Controller. Tokens são insensíveis a maiúsculas/minúsculas.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "protocol.h"

namespace rcl {

enum class Cmd : uint8_t {
  None,
  Help,
  Info,
  Status,
  Mode,
  Speed,
  Position,
  Current,
  Encoder,
  Enable,
  Disable,
  Monitor,
  Limit,
  Pid,
  Errors,
  Clear,
  Can,
  Bitrate,
  Ping,
  Target,
  Watchdog,
  Trace,
  Zero,   // Missão 002A: referência relativa no host
  RPos,   // posição relativa à referência
  Read,   // diagnóstico: leitura de um parâmetro 0x70xx (somente 0x11)
};

enum class Sub : uint8_t {
  None,       // consulta (sem argumento) ou forma simples com valor
  Set,        // ENCODER SET <n>
  Off,        // MONITOR OFF, WATCHDOG OFF, TRACE OFF
  On,         // TRACE ON
  Clear,      // ZERO CLEAR
  Status,     // ZERO STATUS
  RPos,       // LIMIT RPOS <min> <max>
  Center,     // LIMIT CENTER <half_width>
  Scan,       // BITRATE SCAN
  Current,    // LIMIT CURRENT <mA>
  Speed,      // LIMIT SPEED <rpm> | PID SPEED
  Position,   // LIMIT POSITION <min> <max> | PID POSITION
};

struct Command {
  Cmd cmd = Cmd::None;
  Sub sub = Sub::None;
  proto::MotorMode mode = proto::MotorMode::Unknown;
  bool hasValue = false;
  int32_t v1 = 0;  // centi (SPEED/POSITION/CURRENT/LIMIT) ou inteiro (ENCODER SET)
  int32_t v2 = 0;  // segundo valor (LIMIT POSITION max)
  uint32_t u = 0;  // ms, bps ou ID
  char topic[12] = {0};  // HELP <tópico>
  // Preenchidos fora do parser (service / interface local):
  uint8_t origin = 0;      // 0 = serial, 1 = interface local
  uint32_t expectRev = 0;  // != 0: rejeitar (ERR CONFLICT) se Snapshot::rev diferente
};

enum class ParseStatus : uint8_t { Ok, Empty, UnknownCommand, MissingArg, BadArg, TooManyArgs, TooLong };

struct ParseResult {
  ParseStatus status = ParseStatus::Empty;
  Command cmd;
  char msg[64] = {0};  // detalhe legível em caso de erro
};

constexpr size_t kMaxLine = 96;
constexpr uint32_t kMonitorMinMs = 50;
constexpr uint32_t kMonitorMaxMs = 10000;
constexpr uint32_t kMonitorDefaultMs = 250;
constexpr uint32_t kWatchdogMinMs = 500;
constexpr uint32_t kWatchdogMaxMs = 600000;

ParseResult parseLine(const char* line);

const char* parseStatusName(ParseStatus s);

}  // namespace rcl
