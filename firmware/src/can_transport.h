// Transporte CAN sobre o driver TWAI do ESP-IDF (CAN 2.0B, quadros estendidos).
// Não usa a classe UnitRollerCAN do M5: ver docs/decisions/0002-biblioteca-vs-driver-proprio.md.
#pragma once
#include "bus.h"

class TwaiBus : public rcl::IBus {
 public:
  bool begin(int txPin, int rxPin, uint32_t bps);

  rcl::BusErr transact(const rcl::proto::Frame& req, const rcl::proto::Match& m, rcl::proto::Frame& reply,
                       uint32_t timeoutMs) override;
  bool setBitrate(uint32_t bps) override;
  uint32_t bitrate() const override { return bps_; }
  void diag(rcl::BusDiag& out) override;
  uint32_t nowMs() const override;
  uint32_t nowUs() const override;
  void setTrace(bool on) override { trace_ = on; }
  bool trace() const override { return trace_; }
  void setTraceOut(void (*fn)(const char*)) { traceOut_ = fn; }

 private:
  bool install(uint32_t bps);
  void uninstall();
  void abortPending();
  void traceFrame(char dir, char tag, uint32_t id, bool extd, bool rtr, uint8_t dlc, const uint8_t* data);
  bool trace_ = false;
  void (*traceOut_)(const char*) = nullptr;

  int tx_ = -1, rx_ = -1;
  uint32_t bps_ = 0;
  bool installed_ = false;
  uint32_t framesTx_ = 0, framesRx_ = 0, timeouts_ = 0, restarts_ = 0, txFail_ = 0;
};
