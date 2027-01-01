#pragma once
#include <stdint.h>
#include <string>

// Parses the desktop's newline-delimited JSON (see REFERENCE.md). Free of
// Arduino calls, so it also compiles on a computer.

struct BuddyState {
  int total = 0;
  int running = 0;
  int waiting = 0;
  bool hasTokens = false;  // the desktop has sent a token total
  uint32_t tokens = 0;     // since the desktop app started
  uint32_t tokensToday = 0;
  std::string msg;
  std::string entry;       // newest transcript line
  std::string promptId;    // empty when nothing needs approval
  std::string promptTool;
  std::string promptHint;
};

enum class MsgKind {
  Ignored,   // not valid JSON
  Snapshot,  // BuddyState was updated
  Turn,      // Claude finished a turn
  Command,   // `reply` may hold an ack to send back
  Other,     // valid, nothing to do
};

// What the command handler needs from the rest of the firmware.
struct DeviceInfo {
  std::string name;
  bool secure = false;
  uint32_t uptimeS = 0;
  uint32_t freeHeap = 0;
  uint32_t approved = 0;
  uint32_t denied = 0;
  uint32_t replyS = 0;
  uint32_t level = 0;
};

struct MsgResult {
  MsgKind kind = MsgKind::Ignored;
  std::string reply;     // includes the trailing newline
  std::string newName;   // set by the "name" command
  bool unpair = false;
};

MsgResult handleLine(const char* line, size_t len, const DeviceInfo& dev, BuddyState& state);

std::string permissionReply(const std::string& promptId, bool approve);

// Collects bytes into lines. A line that is too long is dropped whole.
class LineReader {
 public:
  // True when `line` holds a complete line; it stays valid until the next feed().
  bool feed(char c);
  std::string line;

 private:
  static constexpr size_t MAX_LINE = 8192;
  bool done_ = false;
  bool overflow_ = false;
};
