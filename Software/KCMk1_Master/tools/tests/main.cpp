// Selftest entry: every stage's tests, in order.
#include "harness.h"

void runStage1();
void runStage2();
void runStage3();
void runStage4();
void runStage5();
void runStage6();
void runStage7();
void runStage8();
void runStage9();
void runStage10();
void runStage11();
void runStage12();
void runStage13();
void runStage14();
void runStage15();
void runStage16();
void runStage17();

int main() {
  runStage1();
  runStage2();
  runStage3();
  runStage4();
  runStage5();
  runStage6();
  runStage7();
  runStage8();
  runStage9();
  runStage10();
  runStage11();
  runStage12();
  runStage13();
  runStage14();
  runStage15();
  runStage16();
  runStage17();
  int f = g_failsRef(), c = g_checksRef();
  printf(f ? "selftest: %d of %d checks FAILED\n" : "selftest: all %d checks passed\n", f ? f : c, c);
  return f != 0;
}
