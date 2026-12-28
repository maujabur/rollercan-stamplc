// Codificação/decodificação do protocolo CAN do Unit RollerCAN (U188).
// Fonte: "Unit-RollerCAN CAN Control Protocol" (PDF M5Stack) e protocol/M5Stack-Unit-RollerCAN-CAN-Protocol.md
// (M5Unit-RollerCAN-Internal-FW, doc V3.1). Ver docs/references/protocolo-can.md.
//
// CAN 2.0B, quadro estendido (29 bits), 8 bytes, little-endian.
//   ID = (cmd << 24) | (cmd_para << 16) | (host << 8) | alvo
// Respostas têm layouts próprios por tipo de comando (ver decodificadores abaixo).
#pragma once
#include <stdint.h>

namespace rcl {
namespace proto {

struct Frame {
  uint32_t id;
  uint8_t len;
  uint8_t data[8];
};

constexpr uint8_t kHostId = 0x00;          // ID do host usado nos exemplos do fabricante
constexpr uint8_t kDefaultTarget = 0xA8;   // padrão de fábrica do RollerCAN (168)
constexpr uint8_t kDiscoveryReplyLow = 0xFE;

// Tipos de comando (cmd_id). Somente os usados por este projeto.
// Deliberadamente ausentes: 0x07 (alterar CAN ID), 0x0A (salvar flash), 0x0B (bitrate do motor),
// 0x0C-0x0F (proteções), 0x13-0x18 (I2C/posição estendida). Ver docs/decisions/0004-politica-escrita.md.
enum : uint8_t {
  kCmdDiscover = 0x00,
  kCmdStatus = 0x02,
  kCmdEnable = 0x03,
  kCmdDisable = 0x04,
  kCmdClearStall = 0x09,
  kCmdReadParam = 0x11,
  kCmdWriteParam = 0x12,
};

// Índices de parâmetros (Tabela 1 do protocolo).
enum : uint16_t {
  kPOutput = 0x7004,
  kPMode = 0x7005,
  kPCurrent = 0x7006,
  kPSpeed = 0x700A,
  kPPosition = 0x7016,
  kPPosMaxCurrent = 0x7017,
  kPSpdMaxCurrent = 0x7018,
  kPSpeedKp = 0x7020,
  kPSpeedKi = 0x7021,
  kPSpeedKd = 0x7022,
  kPPositionKp = 0x7023,
  kPPositionKi = 0x7024,
  kPPositionKd = 0x7025,
  kPActSpeed = 0x7030,
  kPActPosition = 0x7031,
  kPActCurrent = 0x7032,
  kPEncoder = 0x7033,
  kPVin = 0x7034,
  kPTemp = 0x7035,
  // Somente firmware V3 ou superior (ver docs/references/protocolo-can.md):
  kPFwVersion = 0x7060,
  kPDeviceId = 0x7061,
  kPUid0 = 0x7062,
  kPUid1 = 0x7063,
  kPUid2 = 0x7064,
  kPCanId = 0x7065,
  kPCanBaudIndex = 0x7066,
  kPCommMode = 0x7067,
  kPI2cAddr = 0x7068,
  kPSysStatus = 0x7069,
  kPErrorCode = 0x706A,
  kPStallProtect = 0x706B,
  kPRangeProtect = 0x706C,
};

enum class MotorMode : uint8_t { Unknown = 0, Speed = 1, Position = 2, Current = 3, Encoder = 4 };

// Lista de permissão de escrita: defesa em profundidade contra gravar parâmetros persistentes
// ou de configuração por engano. 0x7002 (salvar flash), 0x7003, 0x7070/71 (calibração) etc. ficam de fora.
bool isWriteAllowed(uint16_t index);

Frame makeSimple(uint8_t cmd, uint8_t target, uint8_t para = 0);
Frame makeRead(uint8_t target, uint16_t index);
Frame makeWrite(uint8_t target, uint16_t index, int32_t value);

struct StatusInfo {
  uint8_t motorId;
  uint8_t hostId;
  uint8_t state;  // 0 espera, 1 execução, 2 erro
  uint8_t mode;   // 1..4
  uint8_t fault;  // bit0 sobretensão, bit1 travamento, bit2 fora de faixa (ID bits 16..18)
  int16_t speedRpm;
  int16_t posDeg;
  int16_t currentMa;
  int16_t vinV;
};

// Decodificadores: retornam false se o quadro não tem o formato esperado.
bool decodeStatus(const Frame& f, StatusInfo& out);
bool decodeParamReply(const Frame& f, uint16_t& index, int32_t& value, uint8_t& host, uint8_t& motor);

// O que se espera como resposta a um pedido.
enum class Expect : uint8_t { Status, Param, Discovery };
struct Match {
  Expect kind;
  uint8_t target;
  uint16_t index;  // apenas para Param
};
bool matches(const Match& m, const Frame& f);

const char* faultName(uint8_t bit);  // bit 0..2
const char* modeName(MotorMode m);
const char* stateName(uint8_t state);

}  // namespace proto
}  // namespace rcl
