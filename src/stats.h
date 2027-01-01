#pragma once
#include <stdint.h>

// Long-running totals behind the mood and stats pages. Scoring follows the
// reference project. Free of Arduino calls; main.cpp saves it to flash.
struct Stats {
  static constexpr uint32_t TOKENS_PER_LEVEL = 50000;
  static constexpr uint32_t TOKENS_PER_PIP = TOKENS_PER_LEVEL / 10;
  static constexpr int REPLIES = 8;

  uint32_t approved = 0;
  uint32_t denied = 0;
  uint32_t tokens = 0;              // counted while this device was listening
  uint16_t replyS[REPLIES] = {};    // seconds taken by recent approvals, newest first
  uint8_t  replyCount = 0;

  void onApprove(uint32_t seconds);
  void onDeny() { denied++; }

  // The desktop sends a running total that restarts with the app; only the
  // growth counts. True when enough has been added to be worth saving.
  bool onDesktopTokens(uint32_t total);

  uint16_t medianReplyS() const;    // 0 with no approvals yet
  int mood() const;                 // 0-4: quick approvals raise it, denials lower it
  uint32_t level() const { return tokens / TOKENS_PER_LEVEL; }
  int fed() const { return tokens % TOKENS_PER_LEVEL / TOKENS_PER_PIP; }  // 0-9

 private:
  bool synced_ = false;
  uint32_t lastTotal_ = 0;
};
