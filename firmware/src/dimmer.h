// Decides whether to dim the screen, from the light sensor and the time of day.
// Plain C++ without Arduino; tested by test/dimmer.cpp.
#pragma once
#include <cstdint>

class Dimmer {
 public:
  // Call about five times a second. Returns true if the screen should be dim.
  // The sensor reads about 0 in bright light; above darkAbove the room counts as dark.
  bool update(int reading, int darkAbove, uint32_t nowMs, bool nightByClock) {
    if (first_) level_ = reading;
    level_ += (reading - level_) * 0.1f;  // smooths over about two seconds
    if (first_) {
      changeSince_ = nowMs;
      first_ = false;
    }
    // A dark room counts as bright again only well below the limit, so the screen cannot flicker back and forth
    const bool wantsChange = dark_ ? level_ < darkAbove * 3 / 8 : level_ > darkAbove;
    if (!wantsChange) changeSince_ = nowMs;
    if (nowMs - changeSince_ >= HOLD_MS) {
      dark_ = !dark_;
      sensorWorks_ = true;
      changeSince_ = nowMs;
    }
    // Until the sensor has noticed darkness once, trust the clock instead
    return sensorWorks_ ? dark_ : nightByClock;
  }

  int level() const { return static_cast<int>(level_); }

 private:
  static constexpr uint32_t HOLD_MS = 5000;
  float level_ = 0;
  uint32_t changeSince_ = 0;
  bool dark_ = false, sensorWorks_ = false, first_ = true;
};
