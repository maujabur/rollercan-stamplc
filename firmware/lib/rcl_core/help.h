#pragma once
namespace rcl {
class LineSink;
// Imprime a ajuda. topic vazio = visão geral. Retorna false se o tópico não existe.
bool printHelp(LineSink& out, const char* topic);
}  // namespace rcl
