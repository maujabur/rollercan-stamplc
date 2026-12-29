#include "console.h"

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <hal/usb_serial_jtag_ll.h>
#include <stdio.h>
#include <string.h>

// Console sobre o USB Serial/JTAG do ESP32-S3.
//
// RX: HWCDC do Arduino-ESP32 2.0.17 (Serial.available/read).
// TX: escrita direta na FIFO de hardware (64 bytes), com flush ao fim de cada bloco, sob mutex. É o mesmo
//     método do VFS do ESP-IDF para o console USB Serial/JTAG sem driver. O caminho de TX do HWCDC (ring
//     buffer + ISR) NÃO é usado: medido em 2026-12-28 (docs/decisions/0006-console-usb-serial-jtag.md), ele
//     perdia ou retinha dados sob carga, com ou sem HWCDC::flush().
//
// Host ausente (porta fechada, cabo solto): a FIFO não esvazia. A primeira escrita espera até kStallUs;
// depois o host é marcado ausente e as escritas seguintes desistem sem esperar até a FIFO voltar a aceitar
// dados. Assim nenhuma tarefa (em especial a de barramento) fica presa na serial. Uma linha cortada assim é
// terminada com CRLF antes da próxima escrita (observado no boot sem terminal, 2026-12-29).

namespace console {

namespace {
SemaphoreHandle_t gLock = nullptr;
volatile uint32_t gDropped = 0;
bool gHostAbsent = false;
bool gPartial = false;  // uma escrita foi interrompida no meio: a linha ficou sem terminação
constexpr uint32_t kStallUs = 50000;  // sem progresso por este tempo: host ausente

// Retorna false se a escrita foi interrompida (host ausente).
bool put(const uint8_t* d, size_t n) {
  size_t done = 0;
  uint32_t lastProgress = micros();
  while (done < n) {
    if (usb_serial_jtag_ll_txfifo_writable()) {
      done += usb_serial_jtag_ll_write_txfifo(d + done, n - done);
      lastProgress = micros();
      gHostAbsent = false;
      if (done < n) usb_serial_jtag_ll_txfifo_flush();  // FIFO cheia: envia o pacote
      continue;
    }
    usb_serial_jtag_ll_txfifo_flush();
    if (gHostAbsent || (micros() - lastProgress) > kStallUs) {
      gHostAbsent = true;
      gDropped += n - done;
      if (done > 0) gPartial = true;
      return false;
    }
    delayMicroseconds(20);
  }
  usb_serial_jtag_ll_txfifo_flush();  // envia o pacote parcial final
  return true;
}
}  // namespace

bool begin() {
  gLock = xSemaphoreCreateMutex();
  Serial.begin(115200);  // HWCDC: usado só para recepção (e reset/upload pelo esptool, que é do hardware)
  return gLock != nullptr;
}

size_t read(uint8_t* buf, size_t max) {
  size_t n = 0;
  while (n < max && Serial.available() > 0) {
    int c = Serial.read();
    if (c < 0) break;
    buf[n++] = static_cast<uint8_t>(c);
  }
  return n;
}

void writeRaw(const char* data, size_t len) {
  if (!gLock) return;
  xSemaphoreTake(gLock, portMAX_DELAY);
  // Se uma linha anterior foi cortada (host ausente), termina-a antes, para não colar na próxima.
  if (gPartial && put(reinterpret_cast<const uint8_t*>("\r\n"), 2)) gPartial = false;
  put(reinterpret_cast<const uint8_t*>(data), len);
  xSemaphoreGive(gLock);
}

void writeLine(const char* text) {
  char buf[256];
  int n = snprintf(buf, sizeof buf - 2, "%s", text);
  if (n < 0) return;
  if (n > static_cast<int>(sizeof buf) - 3) n = sizeof buf - 3;
  buf[n++] = '\r';
  buf[n++] = '\n';
  writeRaw(buf, static_cast<size_t>(n));
}

uint32_t dropped() { return gDropped; }

}  // namespace console
