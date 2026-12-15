#include "gate_tests.h"
#include "listen_button.h"
#include <cstdio>

int main() {
  const int gate = runGateTests(), button = runListenButtonTests();
  std::printf("Command failures %d, button failures %d\n", gate, button);
  return gate || button;
}
