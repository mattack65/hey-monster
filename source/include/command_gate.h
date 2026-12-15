#pragma once
#include <stdint.h>

class CommandGate {
 public:
  enum class State { Muted, Settling, Listening, Command, Cooldown };
  enum class Action { None, Wake, Toggle, Cancel };
  // Shared with the audio suppressor: 80 ms wake beep plus 100 ms acoustic tail.
  static constexpr uint32_t ARM_SETTLE_MS = 100, SETTLE_MS = 180, WINDOW_MS = 5000, COOLDOWN_MS = 3000;
  State state = State::Muted;
  uint32_t wakeGuardMs = SETTLE_MS;
  bool awaitingReply(uint32_t now) const {
    return state == State::Command && now-changed >= wakeGuardMs && now-changed < wakeGuardMs+WINDOW_MS;
  }
  uint32_t changed = 0;
  void mute() { state = State::Muted; }
  bool armed() const { return state != State::Muted; }
  void arm(uint32_t now) { state = State::Settling; changed = now; }
  void tick(uint32_t now) {
    const uint32_t elapsed = now - changed;
    if ((state == State::Settling && elapsed >= ARM_SETTLE_MS) ||
        (state == State::Cooldown && elapsed >= COOLDOWN_MS) ||
        (state == State::Command && elapsed >= wakeGuardMs + WINDOW_MS)) {
      state = State::Listening; changed = now;
    }
  }
  // Call only for ESP_MN_STATE_DETECTED candidates accepted by the model.
  // Its score is not a calibrated percentage; the model owns acoustic thresholds.
  Action accept(int command, float score, uint32_t now, uint32_t eventTime) {
    tick(now);
    if (now - eventTime > 250 || !(score > 0.0f && score <= 1.0f)) return Action::None;
    if (state == State::Listening && command == 1) {
      state = State::Command; changed = now; return Action::Wake;
    }
    if (!awaitingReply(now) || !awaitingReply(eventTime)) return Action::None;
    if (command == 3) {
      state = State::Cooldown; changed = now; return Action::Cancel;
    }
    if (command == 2) {
      // Consume the window before USB output, even if the write fails.
      state = State::Cooldown; changed = now; return Action::Toggle;
    }
    return Action::None;
  }
};
