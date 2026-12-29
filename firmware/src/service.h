// Service: ponte entre as interfaces (CLI serial e interface local) e o Controller.
//
// - Toda interface envia comandos por submit(); nenhuma fala com o motor diretamente.
// - O Controller roda numa tarefa FreeRTOS própria ("bus"), de modo que transações CAN (timeout de dezenas
//   de ms) nunca bloqueiam a leitura serial nem o desenho do display.
// - latest() devolve uma cópia do último Snapshot publicado, sem bloquear e sem gerar tráfego CAN.
// - Comandos da interface local (origin = 1): a resposta não é impressa como resposta de comando na serial
//   (o contrato OK/ERR de scripts continua só para comandos da serial). A serial recebe um evento
//   "! LOCAL <comando> -> <resultado>" e a interface recebe o resultado por takeLocalResult().
#pragma once
#include "controller.h"

namespace service {

void begin(rcl::IBus& bus, const rcl::BuildInfo& info);

// Enfileira um comando. urgent=true coloca à frente da fila (DISABLE). text: linha original (para o log
// de comandos locais). Retorna false se a fila estiver cheia.
bool submit(const rcl::ParseResult& pr, bool urgent = false, const char* text = "");

// Último estado publicado pela tarefa de barramento.
rcl::Snapshot latest();

struct LocalResult {
  uint32_t seq;  // incrementa a cada comando local concluído
  bool ok;
  char text[40];
};
// Copia o último resultado local; retorna true se seq mudou desde lastSeq.
bool takeLocalResult(uint32_t lastSeq, LocalResult& out);

// Escreve uma linha na serial (mesmo canal usado pelo Controller; uma escrita por linha).
void printLine(const char* text);
// Escrita bruta de uma linha longa já terminada em CRLF (captura de tela), numa única escrita.
void printRaw(const char* text, size_t len);

}  // namespace service
