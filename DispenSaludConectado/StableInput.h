#pragma once
#include <stdint.h>

// Unsigned subtraction keeps timing correct across millis() rollover.
class StableInput {
 public:
  explicit StableInput(uint32_t interval = 150) : interval_(interval) {}
  bool update(bool raw, uint32_t now) {
    if (!started_) {
      started_ = true;
      candidate_ = raw;
      since_ = now;
    }
    if (raw != candidate_) {
      candidate_ = raw;
      since_ = now;
    }
    if (uint32_t(now - since_) < interval_) return false;
    if (!ready_ || stable_ != candidate_) {
      stable_ = candidate_;
      ready_ = true;
      return true;
    }
    return false;
  }
  bool ready() const { return ready_; }
  bool value() const { return stable_; }
  bool settled(uint32_t now) const {
    return ready_ && uint32_t(now - since_) >= interval_;
  }
 private:
  uint32_t interval_, since_ = 0;
  bool started_ = false, ready_ = false, candidate_ = false, stable_ = false;
};
