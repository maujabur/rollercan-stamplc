#include "protocol.h"

#include <string.h>

namespace rcl {
namespace proto {

bool isWriteAllowed(uint16_t index) {
  switch (index) {
    case kPMode:
    case kPCurrent:
    case kPSpeed:
    case kPPosition:
    case kPPosMaxCurrent:
    case kPSpdMaxCurrent:
    case kPEncoder:
      return true;
    default:
      return false;
  }
}

static uint32_t makeId(uint8_t cmd, uint8_t para, uint8_t host, uint8_t target) {
  return (static_cast<uint32_t>(cmd & 0x1F) << 24) | (static_cast<uint32_t>(para) << 16) |
         (static_cast<uint32_t>(host) << 8) | target;
}

static void putLe32(uint8_t* p, int32_t v) {
  uint32_t u = static_cast<uint32_t>(v);
  p[0] = static_cast<uint8_t>(u);
  p[1] = static_cast<uint8_t>(u >> 8);
  p[2] = static_cast<uint8_t>(u >> 16);
  p[3] = static_cast<uint8_t>(u >> 24);
}

static int32_t getLe32(const uint8_t* p) {
  uint32_t u = static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
               (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
  return static_cast<int32_t>(u);
}

static int16_t getLe16(const uint8_t* p) {
  return static_cast<int16_t>(static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8));
}

Frame makeSimple(uint8_t cmd, uint8_t target, uint8_t para) {
  Frame f;
  memset(&f, 0, sizeof f);
  f.id = makeId(cmd, para, kHostId, target);
  f.len = 8;
  return f;
}

Frame makeRead(uint8_t target, uint16_t index) {
  Frame f = makeSimple(kCmdReadParam, target);
  f.data[0] = static_cast<uint8_t>(index);
  f.data[1] = static_cast<uint8_t>(index >> 8);
  return f;
}

Frame makeWrite(uint8_t target, uint16_t index, int32_t value) {
  Frame f = makeSimple(kCmdWriteParam, target);
  f.data[0] = static_cast<uint8_t>(index);
  f.data[1] = static_cast<uint8_t>(index >> 8);
  putLe32(&f.data[4], value);
  return f;
}

bool decodeStatus(const Frame& f, StatusInfo& o) {
  if (f.len != 8 || ((f.id >> 24) & 0x1F) != kCmdStatus) return false;
  o.state = (f.id >> 22) & 0x03;
  o.mode = (f.id >> 19) & 0x07;
  o.fault = (f.id >> 16) & 0x07;
  o.motorId = (f.id >> 8) & 0xFF;
  o.hostId = f.id & 0xFF;
  o.speedRpm = getLe16(&f.data[0]);
  o.posDeg = getLe16(&f.data[2]);
  o.currentMa = getLe16(&f.data[4]);
  o.vinV = getLe16(&f.data[6]);
  return true;
}

bool decodeParamReply(const Frame& f, uint16_t& index, int32_t& value, uint8_t& host, uint8_t& motor) {
  if (f.len != 8 || ((f.id >> 24) & 0x1F) != kCmdReadParam) return false;
  if (((f.id >> 16) & 0xFF) != 0) return false;
  if (f.data[2] != 0 || f.data[3] != 0) return false;
  index = static_cast<uint16_t>(f.data[0] | (f.data[1] << 8));
  value = getLe32(&f.data[4]);
  host = (f.id >> 8) & 0xFF;
  motor = f.id & 0xFF;
  return true;
}

bool matches(const Match& m, const Frame& f) {
  switch (m.kind) {
    case Expect::Status: {
      StatusInfo s;
      return decodeStatus(f, s) && s.motorId == m.target && s.hostId == kHostId;
    }
    case Expect::Param: {
      uint16_t idx;
      int32_t v;
      uint8_t host, motor;
      return decodeParamReply(f, idx, v, host, motor) && idx == m.index && host == kHostId && motor == m.target;
    }
    case Expect::Discovery:
      return f.len == 8 && ((f.id >> 24) & 0x1F) == kCmdDiscover && ((f.id >> 16) & 0xFF) == 0 &&
             ((f.id >> 8) & 0xFF) == m.target && (f.id & 0xFF) == kDiscoveryReplyLow;
  }
  return false;
}

const char* faultName(uint8_t bit) {
  switch (bit) {
    case 0: return "overvoltage";
    case 1: return "stall";
    case 2: return "position_range";
    default: return "?";
  }
}

const char* modeName(MotorMode m) {
  switch (m) {
    case MotorMode::Speed: return "SPEED";
    case MotorMode::Position: return "POSITION";
    case MotorMode::Current: return "CURRENT";
    case MotorMode::Encoder: return "ENCODER";
    default: return "UNKNOWN";
  }
}

const char* stateName(uint8_t s) {
  switch (s) {
    case 0: return "STANDBY";
    case 1: return "RUNNING";
    case 2: return "ERROR";
    default: return "?";
  }
}

}  // namespace proto
}  // namespace rcl
