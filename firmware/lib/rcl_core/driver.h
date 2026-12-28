// Driver do RollerCAN: operações tipadas sobre IBus. Sem estado de operador (isso fica no Controller).
#pragma once
#include "bus.h"
#include "protocol.h"

namespace rcl {

enum class DErr : uint8_t { Ok, Timeout, TxFail, Mismatch, NotAllowed };

class RollerDriver {
 public:
  explicit RollerDriver(IBus& bus, uint8_t target = proto::kDefaultTarget) : bus_(bus), target_(target) {}

  uint8_t target() const { return target_; }
  void setTarget(uint8_t t) { target_ = t; }

  DErr ping();                                   // Cmd 0x00, resposta de descoberta
  DErr status(proto::StatusInfo& out);           // Cmd 0x02
  DErr read(uint16_t index, int32_t& value);     // Cmd 0x11
  // Cmd 0x12 + leitura de confirmação (o quadro de resposta não indica sucesso da escrita).
  // tol: diferença admitida entre o valor escrito e o lido (unidades brutas).
  DErr writeVerified(uint16_t index, int32_t value, int32_t tol = 1, proto::StatusInfo* st = nullptr);
  // Escrita (lista de permissão) sem leitura de confirmação, só para obter o quadro de status de resposta.
  DErr writeForStatus(uint16_t index, int32_t value, proto::StatusInfo& st);
  DErr setOutput(bool on, proto::StatusInfo* st = nullptr);  // Cmd 0x03 / 0x04
  DErr clearStall(proto::StatusInfo* st = nullptr);          // Cmd 0x09

 private:
  DErr exchange(const proto::Frame& req, const proto::Match& m, proto::Frame& rep, uint32_t timeoutMs);
  IBus& bus_;
  uint8_t target_;
};

constexpr uint32_t kReplyTimeoutMs = 50;
constexpr int kAttempts = 2;

}  // namespace rcl
