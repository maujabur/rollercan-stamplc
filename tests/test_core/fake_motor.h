// Motor RollerCAN simulado (nível de quadro CAN) para testes no host. Segue o protocolo documentado;
// NÃO é evidência do comportamento do hardware real.
#pragma once
#include <string.h>

#include <string>
#include <utility>
#include <vector>

#include "bus.h"
#include "protocol.h"

using namespace rcl;
using namespace rcl::proto;

class FakeMotor : public IBus {
 public:
  uint8_t id = 0xA8;
  bool down = false;           // sem resposta nenhuma
  bool dropEnableReply = false;  // ignora o comando ENABLE (sem resposta)
  bool ignoreWrites = false;   // reconhece escritas mas não grava (readback diverge)
  bool output = false;
  uint8_t mode = 1;
  uint8_t fault = 0;
  uint8_t state = 0;
  int32_t reg[0x100] = {0};  // índices 0x7000 + i
  uint32_t t = 0;
  uint32_t br = 1000000;
  bool fw3 = true;  // registradores 0x7060+ respondem
  // Firmware V2 (repositório oficial e91629d, 2024-10-14): sem resposta a 0x02; índice desconhecido em 0x11
  // responde com dados zerados SEM eco do índice; ENABLE grava saída=1 mesmo com falha (a ponte não liga).
  bool legacy = false;
  uint32_t framesTx = 0, timeouts = 0;
  std::vector<std::pair<uint16_t, int32_t>> writes;  // log de escritas de parâmetro
  std::vector<uint8_t> cmds;                          // log de comandos (cmd_id) recebidos
  std::vector<uint32_t> bitratesTried;

  FakeMotor() { reg[idx(kPActPosition)] = 0; }

  static int idx(uint16_t i) { return i - 0x7000; }
  int32_t& r(uint16_t i) { return reg[idx(i)]; }

  // IBus
  BusErr transact(const Frame& req, const Match& m, Frame& reply, uint32_t) override {
    ++framesTx;
    t += 1;
    uint8_t cmd = (req.id >> 24) & 0x1F;
    uint8_t target = req.id & 0xFF;
    cmds.push_back(cmd);
    if (down || target != id) return timeout();
    Frame f;
    memset(&f, 0, sizeof f);
    f.len = 8;
    if (legacy && cmd == kCmdStatus) return timeout();
    switch (cmd) {
      case kCmdDiscover:
        f.id = (static_cast<uint32_t>(id) << 8) | 0xFE;
        break;
      case kCmdStatus:
      case kCmdEnable:
      case kCmdDisable:
      case kCmdClearStall:
      case kCmdWriteParam:
        if (cmd == kCmdEnable) {
          if (dropEnableReply) {
            output = true;  // o motor habilitou, mas a resposta se perdeu
            return timeout();
          }
          output = legacy ? true : (fault == 0);
        }
        if (cmd == kCmdDisable) output = false;
        if (cmd == kCmdClearStall) fault = 0;
        if (cmd == kCmdWriteParam) {
          uint16_t index = req.data[0] | (req.data[1] << 8);
          int32_t v = static_cast<int32_t>(req.data[4] | (req.data[5] << 8) | (req.data[6] << 16) |
                                           (static_cast<uint32_t>(req.data[7]) << 24));
          writes.push_back({index, v});
          if (!ignoreWrites) {
            if (index == kPMode) mode = static_cast<uint8_t>(v);
            r(index) = v;
          }
        }
        state = fault ? 2 : (output ? 1 : 0);
        f.id = (2u << 24) | (static_cast<uint32_t>(state) << 22) | (static_cast<uint32_t>(mode) << 19) |
               (static_cast<uint32_t>(fault) << 16) | (static_cast<uint32_t>(id) << 8) | 0x00;
        break;
      case kCmdReadParam: {
        uint16_t index = req.data[0] | (req.data[1] << 8);
        int32_t v = 0;
        if (index == kPOutput) v = output;
        else if (index == kPMode) v = mode;
        else if (index >= 0x7060 && legacy) {
          f.id = (static_cast<uint32_t>(kCmdReadParam) << 24) | (static_cast<uint32_t>(kHostId) << 8) | id;
          if (!matches(m, f)) return timeout();  // dados zerados, índice não ecoado: não casa
          reply = f;
          return BusErr::Ok;
        }
        else if (index >= 0x7060 && !fw3) return timeout();
        else if (index == kPFwVersion) v = 3;
        else if (index == kPErrorCode) v = fault;
        else v = r(index);
        f.id = (static_cast<uint32_t>(kCmdReadParam) << 24) | (static_cast<uint32_t>(kHostId) << 8) | id;
        f.data[0] = index & 0xFF;
        f.data[1] = index >> 8;
        uint32_t u = static_cast<uint32_t>(v);
        f.data[4] = u;
        f.data[5] = u >> 8;
        f.data[6] = u >> 16;
        f.data[7] = u >> 24;
        break;
      }
      default:
        return timeout();
    }
    if (!matches(m, f)) return timeout();
    reply = f;
    return BusErr::Ok;
  }
  BusErr timeout() {
    ++timeouts;
    t += 50;
    return BusErr::Timeout;
  }
  bool setBitrate(uint32_t bps) override {
    bitratesTried.push_back(bps);
    br = bps;
    return true;
  }
  uint32_t bitrate() const override { return br; }
  void diag(BusDiag& o) override {
    memset(&o, 0, sizeof o);
    o.state = "RUNNING";
    o.bitrate = br;
    o.framesTx = framesTx;
    o.timeouts = timeouts;
  }
  uint32_t nowMs() const override { return t; }
  uint32_t nowUs() const override { return t * 1000; }

  bool wrote(uint16_t index) const {
    for (auto& w : writes)
      if (w.first == index) return true;
    return false;
  }
  bool sentCmd(uint8_t c) const {
    for (auto x : cmds)
      if (x == c) return true;
    return false;
  }
  void clearLogs() {
    writes.clear();
    cmds.clear();
  }
};
