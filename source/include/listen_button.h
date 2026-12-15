#pragma once
#include <stdint.h>

class ListenButton {
 public:
  void begin(bool pressed, uint32_t now) {
    raw = stable = pressed;
    changed = now;
  }
  // Return one event per debounced press. Holding the button never repeats.
  bool update(bool pressed, uint32_t now) {
    if (pressed != raw) { raw = pressed; changed = now; }
    if (raw == stable || now - changed < 40) return false;
    stable = raw;
    return stable;
  }
 private:
  bool raw = false, stable = false;
  uint32_t changed = 0;
};

inline int runListenButtonTests() {
  int failures = 0;
  auto check = [&](bool result) { if (!result) ++failures; };
  ListenButton b;
  b.begin(false, 0);
  check(!b.update(true, 10));
  check(!b.update(false, 20));
  check(!b.update(true, 25));
  check(!b.update(true, 64));
  check(b.update(true, 65));
  check(!b.update(true, 5000));
  check(!b.update(false, 5001));
  check(!b.update(true, 5010));
  check(!b.update(false, 5020));
  check(!b.update(false, 5060));
  check(!b.update(true, 5100));
  check(b.update(true, 5140));
  b.begin(true, 0); // Held at startup: release before the first toggle.
  check(!b.update(true, 100));
  check(!b.update(false, 110));
  check(!b.update(false, 150));
  check(!b.update(true, 160));
  check(b.update(true, 200));
  b.begin(false, 0xffffff00u);
  check(!b.update(true, 0xfffffff0u));
  check(!b.update(true, 0x17u));
  check(b.update(true, 0x18u));
  return failures;
}
