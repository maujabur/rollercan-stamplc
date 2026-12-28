// Fronteira entre o núcleo portátil e o transporte CAN (implementado em firmware/src/can_transport.cpp).
#pragma once
#include <stdint.h>

#include "protocol.h"

namespace rcl {

enum class BusErr : uint8_t { Ok, Timeout, TxFail, Down };

struct BusDiag {
  const char* state;  // STOPPED, RUNNING, BUS_OFF, RECOVERING, NOT_INSTALLED
  uint32_t txErrCounter, rxErrCounter, txFailed, rxMissed, rxOverrun, arbLost, busErrors;
  uint32_t msgsToTx, msgsToRx;
  uint32_t framesTx, framesRx, timeouts, restarts;
  uint32_t bitrate;
};

class IBus {
 public:
  virtual ~IBus() {}
  // Descarta quadros pendentes, transmite req e espera o primeiro quadro que casa com m.
  // Em timeout, o transporte DEVE abortar qualquer transmissão pendente (um comando atrasado
  // não pode ser entregue depois que o operador já foi informado da falha).
  virtual BusErr transact(const proto::Frame& req, const proto::Match& m, proto::Frame& reply,
                          uint32_t timeoutMs) = 0;
  virtual bool setBitrate(uint32_t bps) = 0;
  virtual uint32_t bitrate() const = 0;
  virtual void diag(BusDiag& out) = 0;
  virtual uint32_t nowMs() const = 0;
  virtual uint32_t nowUs() const = 0;
  // Exibição opcional de quadros TX/RX (diagnóstico). Padrão: sem suporte.
  virtual void setTrace(bool) {}
  virtual bool trace() const { return false; }
};

}  // namespace rcl
