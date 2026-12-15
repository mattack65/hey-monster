#pragma once
#include "command_gate.h"
#include <math.h>
inline int runGateTests() {
  using A = CommandGate::Action;
  int failures = 0;
  auto check = [&](bool result) { if (!result) ++failures; };
  CommandGate g;
  check(g.accept(1, 1, 100, 100) == A::None);
  g.arm(100);
  check(g.accept(1, 1, 199, 199) == A::None);
  check(g.accept(2, 1, 200, 200) == A::None);
  check(g.state == CommandGate::State::Listening);
  check(g.accept(1, NAN, 610, 610) == A::None);
  check(g.accept(1, 0.0f, 620, 620) == A::None);
  check(g.accept(1, INFINITY, 620, 620) == A::None);
  check(g.accept(1, -0.1f, 620, 620) == A::None);
  check(g.accept(1, 1, 1000, 600) == A::None);
  check(g.accept(1, 0.154f, 1000, 1000) == A::Wake);
  check(g.accept(2, 1, 1179, 1179) == A::None);
  check(g.accept(2, 1.1f, 1180, 1180) == A::None);
  check(g.accept(1, 1, 2000, 2000) == A::None);
  check(g.accept(2, 1, 6500, 6500) == A::None);
  check(g.accept(1, 1, 7000, 7000) == A::Wake);
  check(g.accept(2, 0.487f, 7500, 7500) == A::Toggle);
  check(g.accept(2, 1, 7501, 7501) == A::None);
  check(g.accept(1, 1, 10499, 10499) == A::None);
  check(g.accept(2, 1, 10500, 10500) == A::None);
  check(g.accept(1, 1, 10501, 10501) == A::Wake);
  g.mute();
  check(g.accept(2, 1, 11100, 11100) == A::None);
  g.arm(12000);
  check(g.accept(1, 1, 12500, 12500) == A::Wake);
  check(g.accept(3, 1, 13000, 13000) == A::Cancel);
  check(g.accept(2, 1, 13001, 13001) == A::None);
  g.arm(0xfffffe00u); g.tick(0);
  check(g.state == CommandGate::State::Listening);
  check(g.accept(1, 1, 10, 10) == A::Wake);
  check(g.accept(2, 1, 510, 510) == A::Toggle);
  // A prompt response is accepted as soon as the shorter beep guard ends.
  g.arm(1000);
  check(g.accept(1, 1, 1100, 1100) == A::Wake);
  check(g.accept(2, 1, 1279, 1279) == A::None);
  check(g.accept(2, 1, 1280, 1280) == A::Toggle);
  check(g.accept(2, 1, 1281, 1281) == A::None);
  // The five-second window still expires at its precise boundary.
  g.arm(2000);
  check(g.accept(1, 1, 2100, 2100) == A::Wake);
  check(g.accept(2, 1, 7280, 7280) == A::None);
  // Speech needs a longer playback guard, followed by the full five seconds.
  g.wakeGuardMs=620;
  g.arm(8000);
  check(g.accept(1,1,8100,8100)==A::Wake);
  check(g.accept(2,1,8719,8719)==A::None);
  check(g.accept(2,1,8720,8719)==A::None);
  check(g.accept(2,1,8720,8720)==A::Toggle);
  g.arm(9000);
  check(g.accept(1,1,9100,9100)==A::Wake);
  check(g.accept(2,1,14719,14719)==A::Toggle);
  g.arm(15000);
  check(g.accept(1,1,15100,15100)==A::Wake);
  check(g.accept(2,1,20720,20720)==A::None);
  return failures;
}
