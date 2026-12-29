// Testes da divisão de texto para destaque de números (apresentação da interface local).
#include <unity.h>

#include <string>
#include <vector>

#include "ui_text.h"

using namespace rcl::ui;

static std::vector<std::string> nums(const char* t) {
  Seg s[16];
  int n = splitNumbers(t, s, 16);
  std::vector<std::string> r;
  std::string rebuilt;
  for (int i = 0; i < n; ++i) {
    std::string part(t + s[i].start, s[i].len);
    rebuilt += part;
    if (s[i].number) r.push_back(part);
  }
  TEST_ASSERT_EQUAL_STRING(t, rebuilt.c_str());  // trechos cobrem a linha inteira, em ordem
  return r;
}

void setUp() {}
void tearDown() {}

void test_values_and_units() {
  auto r = nums("SPD 0.00 rpm");
  TEST_ASSERT_EQUAL(1, (int)r.size());
  TEST_ASSERT_EQUAL_STRING("0.00", r[0].c_str());
  r = nums("VIN 11.96 V  T 46 C");
  TEST_ASSERT_EQUAL(2, (int)r.size());
  TEST_ASSERT_EQUAL_STRING("11.96", r[0].c_str());
  TEST_ASSERT_EQUAL_STRING("46", r[1].c_str());
}

void test_signs_hex_and_ratios() {
  auto r = nums("err -0.05 deg");
  TEST_ASSERT_EQUAL_STRING("-0.05", r[0].c_str());
  r = nums("ID 0xA8  mode ENCODER");
  TEST_ASSERT_EQUAL(1, (int)r.size());
  TEST_ASSERT_EQUAL_STRING("0xA8", r[0].c_str());
  r = nums("~43.8/rev, not an angle");
  TEST_ASSERT_EQUAL_STRING("43.8", r[0].c_str());
  r = nums("detents -75");
  TEST_ASSERT_EQUAL_STRING("-75", r[0].c_str());
}

void test_words_with_digits_not_highlighted() {
  TEST_ASSERT_EQUAL(0, (int)nums("FAULT unknown(fw<V3)").size());
  TEST_ASSERT_EQUAL(0, (int)nums("RC fw V3+").size());
  TEST_ASSERT_EQUAL(0, (int)nums("NO SPEED LIMIT IN POS MODE").size());
  auto r = nums("RC fw <V3  PLC 0.3.0");
  TEST_ASSERT_EQUAL(1, (int)r.size());
  TEST_ASSERT_EQUAL_STRING("0.3.0", r[0].c_str());
}

void test_many_numbers_and_limits() {
  auto r = nums("bus err 0 txe 0 rxe 0");
  TEST_ASSERT_EQUAL(3, (int)r.size());
  r = nums("TWAI RUNNING 1000000 bps UP");
  TEST_ASSERT_EQUAL_STRING("1000000", r[0].c_str());
  Seg s[2];
  int n = splitNumbers("a 1 b 2 c 3", s, 2);  // poucos trechos: o resto fica num trecho comum
  TEST_ASSERT_EQUAL(2, n);
  TEST_ASSERT_EQUAL(11, s[0].len + s[1].len);
  TEST_ASSERT_EQUAL(0, splitNumbers("", s, 2));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_values_and_units);
  RUN_TEST(test_signs_hex_and_ratios);
  RUN_TEST(test_words_with_digits_not_highlighted);
  RUN_TEST(test_many_numbers_and_limits);
  return UNITY_END();
}
