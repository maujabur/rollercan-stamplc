// Bancada RollerCAN + StamPLC. Missão 001: CLI serial + CAN. Missão 002: interface local.
// Camadas: board (pinos/serial/M5Unified) -> can_transport (TWAI) -> rcl_core (protocolo, driver, controller,
//          modelo da UI) -> service (tarefa de barramento) -> CLI (este arquivo) e ui_task (display + botões).
#include <Arduino.h>
#include <M5Unified.h>
#include <strings.h>

#include "board.h"
#include "can_transport.h"
#include "console.h"
#include "service.h"
#include "ui_task.h"

#ifndef FW_GIT
#define FW_GIT "nogit"
#endif
#define FW_VERSION "0.4.0"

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
  // SCREEN: captura do framebuffer da interface local. Não é comando de controle: não passa pelo Controller.
  if (pr.status == rcl::ParseStatus::UnknownCommand && strcasecmp(gLine, "SCREEN") == 0) {
    uitask::requestCapture();
    return;
  }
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
  info.hostSupplyCentiV = board::cachedSupplyCentiV;
  // Primeira leitura da entrada (INA226) antes de iniciar as tarefas, para o aviso de boot.
  {
    const float mv = M5.Power.getExtVoltage(m5::ext_port_mask_t::ext_PWRCAN);
    board::storeSupplyCentiV(mv > 100.0f, static_cast<int32_t>(mv / 10.0f + 0.5f));
  }
  uitask::begin(FW_VERSION);
  static char ui[48];
  int w, h, rot;
  uitask::geometry(w, h, rot);
  snprintf(ui, sizeof ui, "display=%dx%d rotation=%d buttons=A,B,C", w, h, rot);
  info.uiInfo = ui;
  service::begin(gBus, info);
  // Nada habilita a saída aqui. O Controller só sonda o motor e garante OFF (ver Controller::boot).
}

void loop() {
  uint8_t in[64];
  const size_t got = console::read(in, sizeof in);
  for (size_t i = 0; i < got; ++i) {
    const int ch = in[i];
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
