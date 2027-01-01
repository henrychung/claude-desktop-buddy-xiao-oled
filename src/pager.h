#pragma once
#include <stdint.h>

// Opens and steps through the extra pages: hold Approve to open, Approve for
// the next page, Deny to close. Closes itself when left alone.
class Pager {
 public:
  static constexpr uint32_t HOLD_MS = 600;
  static constexpr uint32_t TIMEOUT_MS = 15000;
  static constexpr int PAGES = 2;

  // `allowed` is false while something more important is on screen. That closes
  // the page and cancels a hold, so a button held since answering a prompt
  // can't open one.
  void update(uint32_t now, bool approvePressed, bool approveDown, bool denyPressed, bool allowed) {
    if (!allowed) { page_ = 0; holding_ = false; return; }
    if (page_ && (approvePressed || denyPressed)) {
      page_ = denyPressed ? 0 : (page_ + 1) % (PAGES + 1);
      usedMs_ = now;
    } else if (approvePressed) {
      holding_ = true;
      holdMs_ = now;
    }
    if (!approveDown) holding_ = false;
    if (holding_ && now - holdMs_ >= HOLD_MS) {
      holding_ = false;
      page_ = 1;
      usedMs_ = now;
    }
    if (page_ && now - usedMs_ > TIMEOUT_MS) page_ = 0;
  }

  int page() const { return page_; }  // 0 when closed

 private:
  int page_ = 0;
  bool holding_ = false;
  uint32_t holdMs_ = 0, usedMs_ = 0;
};
