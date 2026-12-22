#pragma once
// Pure C++ (no Arduino headers) so it can be unit-tested on a PC.
#include <cmath>

enum class PuckEvent { None, Lifted, SetDown };

struct LiftDetectorConfig {
  float minPresentG = 3.0f;     // below this the platform counts as empty
  float liftFraction = 0.5f;    // lifted when weight < baseline * this
  float stableBandG = 0.8f;     // max-min over the window to count as stable
  int stableSamples = 10;       // 1 s at 10 Hz
  int liftDebounce = 3;         // consecutive low samples
};

class LiftDetector {
 public:
  explicit LiftDetector(LiftDetectorConfig c = {}) : cfg(c) {}

  // Feed one reading (grams). Returns an event if the state changed.
  // After Lifted: baselineG() is the weight before lifting.
  // After SetDown: stableG() is the weight it came back at.
  PuckEvent update(float g) {
    push(g);
    switch (state) {
      case State::Empty:
        if (stable() && mean() > cfg.minPresentG) { base = mean(); state = State::Present; }
        return PuckEvent::None;
      case State::Present:
        if (stable() && mean() > cfg.minPresentG) base = mean();
        if (g < base * cfg.liftFraction) { if (++low >= cfg.liftDebounce) { low = 0; state = State::Lifted; resetWindow(); return PuckEvent::Lifted; } }
        else low = 0;
        return PuckEvent::None;
      case State::Lifted:
        if (stable() && mean() > cfg.minPresentG) { stableWeight = mean(); base = stableWeight; state = State::Present; return PuckEvent::SetDown; }
        return PuckEvent::None;
    }
    return PuckEvent::None;
  }

  bool isLifted() const { return state == State::Lifted; }
  float baselineG() const { return base; }
  float stableG() const { return stableWeight; }
  // Current best estimate for heartbeats (valid when not lifted).
  float currentG() const { return count ? mean() : 0.0f; }

 private:
  enum class State { Empty, Present, Lifted } state = State::Empty;
  LiftDetectorConfig cfg;
  static const int MAXW = 32;
  float win[MAXW] = {0};
  int n = 0, count = 0, low = 0;
  float base = 0, stableWeight = 0;

  void push(float g) { win[n] = g; n = (n + 1) % cfg.stableSamples; if (count < cfg.stableSamples) count++; }
  void resetWindow() { count = 0; n = 0; }
  bool stable() const {
    if (count < cfg.stableSamples) return false;
    float lo = win[0], hi = win[0];
    for (int i = 1; i < cfg.stableSamples; i++) { if (win[i] < lo) lo = win[i]; if (win[i] > hi) hi = win[i]; }
    return (hi - lo) <= cfg.stableBandG;
  }
  float mean() const { float s = 0; int c = count < cfg.stableSamples ? count : cfg.stableSamples; for (int i = 0; i < c; i++) s += win[i]; return c ? s / c : 0; }
};
