// Console serial sobre o USB Serial/JTAG do ESP32-S3 (HWCDC do Arduino-ESP32 2.0.17), com escrita por linha
// sob mutex e sem HWCDC::flush() (que descarta dados). Ver console.cpp e
// docs/decisions/0006-console-usb-serial-jtag.md.
//
// - writeLine/writeRaw: uma linha por chamada (várias tarefas escrevem). Espera limitada pelo
//   esvaziamento; sem terminal lendo, não trava a tarefa que escreve.
// - read: não bloqueante.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace console {

bool begin();
size_t read(uint8_t* buf, size_t max);
void writeLine(const char* text);            // acrescenta CRLF
void writeRaw(const char* data, size_t len);  // dados já com CRLF
uint32_t dropped();                           // bytes descartados por falta de leitor (diagnóstico)

}  // namespace console
