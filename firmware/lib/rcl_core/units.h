// Conversões de unidades físicas <-> protocolo RollerCAN (ponto fixo "centi", valor x100).
// Sem dependência de Arduino: compilável no host para testes.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace rcl {

// O protocolo usa int32 com escala x100 (0,01 RPM, 0,01 mA, 0,01 grau) e faixa +-2.100.000.000.
constexpr int32_t kCentiMax = 2100000000;

// Converte texto decimal ("-12.5", "+3", "0.01") em centi. No máximo 2 casas decimais
// (resolução do protocolo); mais casas é erro, nunca arredondamento silencioso.
// Rejeita vazio, expoente, lixo após o número e valores fora de +-kCentiMax.
bool parseCenti(const char* s, int32_t& out);

// Inteiro decimal com sinal (contagens de encoder).
bool parseInt32(const char* s, int32_t& out);

// Inteiro sem sinal, decimal ou hexadecimal com prefixo 0x (ex.: "168", "0xA8").
bool parseUint(const char* s, uint32_t& out);

// Formata centi como decimal com 2 casas ("-12.50"). Retorna o tamanho escrito.
size_t formatCenti(char* buf, size_t n, int32_t centi);

// Valor absoluto seguro (INT32_MIN não ocorre dentro de kCentiMax).
inline int32_t absCenti(int32_t v) { return v < 0 ? -v : v; }

// Multiplicação/divisão inteira de unidades físicas inteiras para centi, com checagem de faixa.
bool wholeToCenti(int32_t whole, int32_t& out);

}  // namespace rcl
