#pragma once
#include <stdint.h>
#include <string>
#include <clib/u8g2.h>

#include "protocol.h"
#include "stats.h"

// Draws one 128x64 frame. Free of Arduino calls, so it also compiles on a
// computer.

enum class Screen {
  Passkey,    // show the pairing code
  Offline,    // no desktop connected
  Status,     // idle or working
  Attention,  // Claude is waiting, but not for something we can answer
  Prompt,     // approve or deny
  Sent,       // decision sent, waiting for the desktop to move on
  Mood,       // mood, fed and level
  Stats,      // counts and tokens
};

struct UiModel {
  Screen screen = Screen::Offline;
  const BuddyState* state = nullptr;
  const Stats* stats = nullptr;
  std::string name;        // name to look for in the desktop's device list
  std::string displayName; // name given to it from the desktop
  int32_t passkey = 0;
  bool connected = false;  // BLE link is up
  bool celebrate = false;  // Claude just finished a turn
  bool approved = false;   // which decision was sent
  bool invert = false;     // flash
  uint32_t now = 0;
  uint32_t since = 0;      // when this screen's content appeared; starts scrolling
  uint32_t entrySince = 0; // same, for the transcript line
};

void uiDraw(u8g2_t* g, const UiModel& m);
