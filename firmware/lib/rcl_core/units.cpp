#include "units.h"

#include <stdio.h>

namespace rcl {

bool wholeToCenti(int32_t whole, int32_t& out) {
  int64_t v = static_cast<int64_t>(whole) * 100;
  if (v > kCentiMax || v < -static_cast<int64_t>(kCentiMax)) return false;
  out = static_cast<int32_t>(v);
  return true;
}

static bool fit(int64_t v, int32_t& out) {
  if (v > kCentiMax || v < -static_cast<int64_t>(kCentiMax)) return false;
  out = static_cast<int32_t>(v);
  return true;
}

bool relToAbs(int32_t zero, int32_t rel, int32_t& abs) { return fit(static_cast<int64_t>(zero) + rel, abs); }
bool absToRel(int32_t zero, int32_t abs, int32_t& rel) { return fit(static_cast<int64_t>(abs) - zero, rel); }

void turnsResidual(int32_t centiDeg, int32_t& turns, int32_t& residualCenti) {
  const int64_t v = centiDeg;
  int64_t t = v / 36000;
  int64_t r = v % 36000;
  if (r < 0) {
    r += 36000;
    t -= 1;
  }
  turns = static_cast<int32_t>(t);
  residualCenti = static_cast<int32_t>(r);
}

bool parseCenti(const char* s, int32_t& out) {
  if (!s || !*s) return false;
  bool neg = false;
  if (*s == '+' || *s == '-') {
    neg = (*s == '-');
    ++s;
  }
  int64_t whole = 0;
  int intDigits = 0;
  while (*s >= '0' && *s <= '9') {
    whole = whole * 10 + (*s - '0');
    if (++intDigits > 10) return false;  // evita estouro antes da checagem de faixa
    ++s;
  }
  int64_t frac = 0;
  int fracDigits = 0;
  if (*s == '.') {
    ++s;
    while (*s >= '0' && *s <= '9') {
      if (fracDigits >= 2) return false;  // resolução do protocolo é 0,01
      frac = frac * 10 + (*s - '0');
      ++fracDigits;
      ++s;
    }
  }
  if (*s != '\0') return false;
  if (intDigits == 0 && fracDigits == 0) return false;
  if (fracDigits == 1) frac *= 10;
  int64_t v = whole * 100 + frac;
  if (v > kCentiMax) return false;
  out = static_cast<int32_t>(neg ? -v : v);
  return true;
}

bool parseInt32(const char* s, int32_t& out) {
  if (!s || !*s) return false;
  bool neg = false;
  if (*s == '+' || *s == '-') {
    neg = (*s == '-');
    ++s;
  }
  if (!*s) return false;
  int64_t v = 0;
  while (*s >= '0' && *s <= '9') {
    v = v * 10 + (*s - '0');
    if (v > 2147483648LL) return false;
    ++s;
  }
  if (*s != '\0') return false;
  if (neg) v = -v;
  if (v > INT32_MAX || v < INT32_MIN) return false;
  out = static_cast<int32_t>(v);
  return true;
}

bool parseUint(const char* s, uint32_t& out) {
  if (!s || !*s) return false;
  int base = 10;
  if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
    base = 16;
    s += 2;
    if (!*s) return false;
  }
  uint64_t v = 0;
  for (; *s; ++s) {
    int d;
    if (*s >= '0' && *s <= '9') d = *s - '0';
    else if (base == 16 && *s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
    else if (base == 16 && *s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
    else return false;
    v = v * base + d;
    if (v > 0xFFFFFFFFULL) return false;
  }
  out = static_cast<uint32_t>(v);
  return true;
}

size_t formatCenti(char* buf, size_t n, int32_t centi) {
  if (!buf || n == 0) return 0;
  int64_t v = centi;
  const char* sign = "";
  if (v < 0) {
    sign = "-";
    v = -v;
  }
  int r = snprintf(buf, n, "%s%ld.%02ld", sign, static_cast<long>(v / 100), static_cast<long>(v % 100));
  if (r < 0) return 0;
  return static_cast<size_t>(r) < n ? static_cast<size_t>(r) : n - 1;
}

}  // namespace rcl
