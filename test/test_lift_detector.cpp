// Host-side test: g++ -std=c++17 -I src test/test_lift_detector.cpp -o /tmp/ld && /tmp/ld
#include <cstdio>
#include <vector>
#include "lift_detector.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

struct Run { int lifted = 0, setdown = 0; float base = 0, back = 0; };
static void feed(LiftDetector& d, Run& r, float g, int n) {
  for (int i = 0; i < n; i++) {
    float noisy = g + ((i % 3) - 1) * 0.2f;
    PuckEvent e = d.update(noisy);
    if (e == PuckEvent::Lifted) { r.lifted++; r.base = d.baselineG(); }
    if (e == PuckEvent::SetDown) { r.setdown++; r.back = d.stableG(); }
  }
}

int main() {
  { // pill bottle 120 g -> lift -> back at 118.9 g
    LiftDetector d; Run r;
    feed(d, r, 0, 20);            // empty
    feed(d, r, 120, 30);          // placed
    CHECK(r.lifted == 0);
    feed(d, r, 0, 15);            // lifted
    CHECK(r.lifted == 1); CHECK(r.base > 119.5f && r.base < 120.5f);
    feed(d, r, 40, 3); feed(d, r, 118.9f, 30);   // wobble then set down
    CHECK(r.setdown == 1); CHECK(r.back > 118.5f && r.back < 119.3f);
  }
  { // never put back
    LiftDetector d; Run r;
    feed(d, r, 25, 40); feed(d, r, 0, 200);
    CHECK(r.lifted == 1); CHECK(r.setdown == 0); CHECK(d.isLifted());
  }
  { // slow drift (e.g. temperature) is not a lift
    LiftDetector d; Run r;
    feed(d, r, 50, 30);
    for (int i = 0; i < 100; i++) feed(d, r, 50 - i * 0.05f, 1);
    CHECK(r.lifted == 0);
  }
  { // light item (toothbrush 18 g) still detected
    LiftDetector d; Run r;
    feed(d, r, 18, 30); feed(d, r, 0, 10); feed(d, r, 18, 30);
    CHECK(r.lifted == 1); CHECK(r.setdown == 1);
  }
  printf(failures ? "FAILED\n" : "ok\n");
  return failures ? 1 : 0;
}
