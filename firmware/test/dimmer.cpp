// Run: c++ -std=c++17 dimmer.cpp -o /tmp/dimmer && /tmp/dimmer
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "../src/dimmer.h"

struct Room {
  Dimmer dimmer;
  uint32_t now = 4294960000u;  // close to where the millisecond counter wraps
  bool run(int reading, int seconds, bool night) {
    bool dim = false;
    for (int i = 0; i < seconds * 5; i++) dim = dimmer.update(reading, 400, now += 200, night);
    return dim;
  }
};

int main() {
  Room r;
  assert(!r.run(0, 60, false));   // bright day
  assert(r.run(0, 60, true));     // sensor never saw darkness: the clock decides
  assert(r.run(900, 20, false));  // dark room by day
  assert(r.run(300, 60, false));  // in between: stays dim
  assert(!r.run(0, 20, true));    // lamp on at night: bright, the sensor is trusted now
  assert(!r.run(300, 60, true));  // in between: stays bright
  assert(!r.run(900, 2, true));   // a passing shadow
  assert(!r.run(0, 20, true));
  assert(r.run(900, 20, true));
  puts("dimmer: ok");
}
