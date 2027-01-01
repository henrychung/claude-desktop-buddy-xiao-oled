#include "stats.h"

#include <algorithm>

void Stats::onApprove(uint32_t seconds) {
  approved++;
  std::copy_backward(replyS, replyS + REPLIES - 1, replyS + REPLIES);
  replyS[0] = (uint16_t)std::min<uint32_t>(seconds, UINT16_MAX);
  if (replyCount < REPLIES) replyCount++;
}

bool Stats::onDesktopTokens(uint32_t total) {
  // The first total after a restart includes tokens that may already have been
  // counted, so it only sets the starting point. So does a drop, which means
  // the desktop app restarted.
  uint32_t added = synced_ && total > lastTotal_ ? total - lastTotal_ : 0;
  synced_ = true;
  lastTotal_ = total;
  uint32_t before = tokens;
  tokens += added;
  return tokens / TOKENS_PER_PIP != before / TOKENS_PER_PIP;
}

uint16_t Stats::medianReplyS() const {
  if (!replyCount) return 0;
  uint16_t sorted[REPLIES];
  std::copy(replyS, replyS + replyCount, sorted);
  std::sort(sorted, sorted + replyCount);
  return sorted[replyCount / 2];
}

int Stats::mood() const {
  uint16_t s = medianReplyS();
  int mood = !replyCount ? 2 : s < 15 ? 4 : s < 30 ? 3 : s < 60 ? 2 : s < 120 ? 1 : 0;
  if (approved + denied >= 3) {  // too few decisions say nothing
    if (denied > approved) mood -= 2;
    else if (denied * 2 > approved) mood -= 1;
  }
  return std::max(mood, 0);
}
