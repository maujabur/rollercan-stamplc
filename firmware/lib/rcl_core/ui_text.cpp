#include "ui_text.h"

#include <string.h>

namespace rcl {
namespace ui {

namespace {
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isAlnum(char c) { return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool isHex(char c) { return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

// Tamanho do número que começa em i, ou 0 se não houver número ali.
int numberAt(const char* s, int i) {
  if (i > 0 && isAlnum(s[i - 1])) return 0;
  int j = i;
  if ((s[j] == '-' || s[j] == '+') && isDigit(s[j + 1])) ++j;
  if (!isDigit(s[j])) return 0;
  if (s[j] == '0' && (s[j + 1] == 'x' || s[j + 1] == 'X') && isHex(s[j + 2])) {
    j += 2;
    while (isHex(s[j])) ++j;
  } else {
    while (isDigit(s[j]) || (s[j] == '.' && isDigit(s[j + 1]))) ++j;
  }
  if (isAlnum(s[j]) && !(s[j] == 'x' || s[j] == 'X')) return 0;  // "3a", "10ms": colado a letras
  return j - i;
}
}  // namespace

int splitNumbers(const char* text, Seg* out, int maxOut) {
  if (!text || maxOut <= 0) return 0;
  const int n = static_cast<int>(strlen(text));
  int count = 0, runStart = 0;
  auto push = [&](int start, int len, bool number) {
    if (len <= 0) return;
    if (count == maxOut - 1 && start + len < n) {  // último espaço: resto da linha num trecho comum
      out[count++] = Seg{static_cast<uint8_t>(start), static_cast<uint8_t>(n - start), false};
      runStart = n;
      return;
    }
    if (count < maxOut) out[count++] = Seg{static_cast<uint8_t>(start), static_cast<uint8_t>(len), number};
  };
  int i = 0;
  while (i < n && count < maxOut && runStart < n) {
    const int len = numberAt(text, i);
    if (len > 0) {
      push(runStart, i - runStart, false);
      if (runStart >= n) break;
      push(i, len, true);
      i += len;
      runStart = i;
    } else {
      ++i;
    }
  }
  if (runStart < n && count < maxOut) push(runStart, n - runStart, false);
  return count;
}

}  // namespace ui
}  // namespace rcl
