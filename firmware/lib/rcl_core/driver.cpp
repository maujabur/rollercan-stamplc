#include "driver.h"

namespace rcl {

using namespace proto;

DErr RollerDriver::exchange(const Frame& req, const Match& m, Frame& rep, uint32_t timeoutMs) {
  DErr last = DErr::Timeout;
  for (int a = 0; a < kAttempts; ++a) {
    BusErr e = bus_.transact(req, m, rep, timeoutMs);
    if (e == BusErr::Ok) return DErr::Ok;
    last = (e == BusErr::Timeout) ? DErr::Timeout : DErr::TxFail;
  }
  return last;
}

DErr RollerDriver::ping() {
  Frame rep;
  return exchange(makeSimple(kCmdDiscover, target_), Match{Expect::Discovery, target_, 0}, rep, kReplyTimeoutMs);
}

DErr RollerDriver::status(StatusInfo& out) {
  Frame rep;
  DErr e = exchange(makeSimple(kCmdStatus, target_), Match{Expect::Status, target_, 0}, rep, kReplyTimeoutMs);
  if (e != DErr::Ok) return e;
  return decodeStatus(rep, out) ? DErr::Ok : DErr::Mismatch;
}

DErr RollerDriver::read(uint16_t index, int32_t& value) {
  Frame rep;
  DErr e = exchange(makeRead(target_, index), Match{Expect::Param, target_, index}, rep, kReplyTimeoutMs);
  if (e != DErr::Ok) return e;
  uint16_t idx;
  uint8_t h, m;
  return decodeParamReply(rep, idx, value, h, m) ? DErr::Ok : DErr::Mismatch;
}

DErr RollerDriver::writeVerified(uint16_t index, int32_t value, int32_t tol, StatusInfo* st) {
  if (st) st->motorId = 0xFF;  // marca "sem quadro"
  if (!isWriteAllowed(index)) return DErr::NotAllowed;
  Frame rep;
  DErr e = exchange(makeWrite(target_, index, value), Match{Expect::Status, target_, 0}, rep, kReplyTimeoutMs);
  if (e != DErr::Ok) return e;
  if (st && !decodeStatus(rep, *st)) st->motorId = 0xFF;
  int32_t back = 0;
  e = read(index, back);
  if (e != DErr::Ok) return e;
  int64_t d = static_cast<int64_t>(back) - value;
  if (d < 0) d = -d;
  return d <= tol ? DErr::Ok : DErr::Mismatch;
}

DErr RollerDriver::writeForStatus(uint16_t index, int32_t value, StatusInfo& st) {
  if (!isWriteAllowed(index)) return DErr::NotAllowed;
  Frame rep;
  DErr e = exchange(makeWrite(target_, index, value), Match{Expect::Status, target_, 0}, rep, kReplyTimeoutMs);
  if (e != DErr::Ok) return e;
  return decodeStatus(rep, st) ? DErr::Ok : DErr::Mismatch;
}

DErr RollerDriver::setOutput(bool on, StatusInfo* st) {
  Frame rep;
  DErr e = exchange(makeSimple(on ? kCmdEnable : kCmdDisable, target_), Match{Expect::Status, target_, 0}, rep,
                    kReplyTimeoutMs);
  if (e != DErr::Ok) return e;
  if (st && !decodeStatus(rep, *st)) return DErr::Mismatch;
  return DErr::Ok;
}

DErr RollerDriver::clearStall(StatusInfo* st) {
  Frame rep;
  DErr e = exchange(makeSimple(kCmdClearStall, target_), Match{Expect::Status, target_, 0}, rep, kReplyTimeoutMs);
  if (e != DErr::Ok) return e;
  if (st && !decodeStatus(rep, *st)) return DErr::Mismatch;
  return DErr::Ok;
}

}  // namespace rcl
