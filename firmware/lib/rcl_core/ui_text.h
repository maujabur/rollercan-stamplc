// Divisão de uma linha de texto em trechos numéricos e não numéricos, para desenhar os números em
// destaque ("SPD [0.00] rpm"). Só apresentação: não altera o conteúdo das linhas.
//
// Número: começa num dígito (ou sinal seguido de dígito) que não esteja colado a uma letra ou dígito
// anterior, e segue por dígitos e pontos. "0x" seguido de hexadecimais também conta ("0xA8").
// Assim "fw<V3" e "x10" não são destacados, mas "-0.05", "43.8/rev" e "1000000 bps" são.
#pragma once
#include <stdint.h>

namespace rcl {
namespace ui {

struct Seg {
  uint8_t start;
  uint8_t len;
  bool number;
};

// Retorna o número de trechos escritos em out (no máximo maxOut; o restante vira um trecho final comum).
int splitNumbers(const char* text, Seg* out, int maxOut);

}  // namespace ui
}  // namespace rcl
