// Bancada RollerCAN + StamPLC. Missão 001: CLI serial + CAN.
// Camadas: board (pinos/serial) -> can_transport (TWAI) -> rcl_core (protocolo, driver, controller)
//          -> service (tarefa de barramento) -> CLI (este arquivo). Interface local: Missão 002.
#include <Arduino.h>

#include "board.h"
#include "can_transport.h"
#include "service.h"

#ifndef FW_GIT
#define FW_GIT "nogit"
#endif
#define FW_VERSION "0.2.0"

static TwaiBus gBus;

// Leitor de linhas não bloqueante. Aceita CR, LF ou CRLF; backspace/DEL edita a linha.
static char gLine[rcl::kMaxLine + 2];
static size_t gLen = 0;
static bool gOverflow = false;

static void handleLine() {
  gLine[gLen] = '\0';
  rcl::ParseResult pr;
  if (gOverflow) {
    pr.status = rcl::ParseStatus::TooLong;
    snprintf(pr.msg, sizeof pr.msg, "line longer than %u chars", (unsigned)rcl::kMaxLine);
  } else {
    pr = rcl::parseLine(gLine);
  }
  gLen = 0;
  gOverflow = false;
  if (pr.status == rcl::ParseStatus::Empty) return;
  const bool urgent = pr.status == rcl::ParseStatus::Ok && pr.cmd.cmd == rcl::Cmd::Disable;
  if (!service::submit(pr, urgent)) service::printLine("ERR BUSY command queue full, retry");
}

void setup() {
  board::init();
  gBus.setTraceOut(service::printLine);
  if (!gBus.begin(board::kCanTx, board::kCanRx, 1000000)) {
    delay(200);
    service::printLine("! CAN_INIT_FAILED TWAI driver could not start; commands will report LINK errors");
  }
  rcl::BuildInfo info;
  info.version = FW_VERSION;
  info.git = FW_GIT;
  info.canTxPin = board::kCanTx;
  info.canRxPin = board::kCanRx;
  info.hostSupplyCentiV = board::readSupplyCentiV;
  service::begin(gBus, info);
  // Nada habilita a saída aqui. O Controller só sonda o motor e garante OFF (ver Controller::boot).
}

void loop() {
  while (Serial.available() > 0) {
    int ch = Serial.read();
    if (ch == '\r' || ch == '\n') {
      handleLine();
    } else if (ch == 0x08 || ch == 0x7F) {
      if (gLen > 0) --gLen;
    } else if (ch >= 0x20 && ch < 0x7F) {
      if (gLen < rcl::kMaxLine + 1) gLine[gLen++] = static_cast<char>(ch);
      else gOverflow = true;
    }
  }
  delay(2);
}
