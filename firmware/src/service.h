// Service: ponte entre as interfaces (CLI serial hoje, display + botões na Missão 002) e o Controller.
//
// - Toda interface envia comandos por submit(); nenhuma fala com o motor diretamente.
// - O Controller roda numa tarefa FreeRTOS própria ("bus"), de modo que transações CAN (com timeout
//   de dezenas de ms) nunca bloqueiam leitura serial nem, futuramente, o desenho do display.
// - latest() devolve uma cópia do último Snapshot publicado, sem bloquear. A interface local deve usar isto
//   para desenhar e submit() para agir: mesmo estado, mesma lógica de controle que a CLI.
#pragma once
#include "controller.h"

namespace service {

void begin(rcl::IBus& bus, const rcl::BuildInfo& info);

// Enfileira um comando. urgent=true coloca à frente da fila (usado para DISABLE).
// Retorna false se a fila estiver cheia (o chamador deve avisar o operador).
bool submit(const rcl::ParseResult& pr, bool urgent = false);

// Último estado publicado pela tarefa de barramento.
rcl::Snapshot latest();

// Escreve uma linha de resposta na saída serial (mesmo canal usado pelo Controller).
void printLine(const char* text);

}  // namespace service
