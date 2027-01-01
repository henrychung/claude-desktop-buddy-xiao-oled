#include "ui.h"

#include <stdio.h>
#include <vector>

// The first 16 rows are a different colour on two-colour panels, so headers
// stay inside them.
static constexpr int W = 128, H = 64;
static constexpr int HEADER_H = 14;
static const uint8_t* const FONT = u8g2_font_6x12_tr;
static const uint8_t* const FONT_BOLD = u8g2_font_7x13B_tr;
static constexpr int CHAR_W = 6, LINE_H = 12;

static void text(u8g2_t* g, int x, int y, const std::string& s) {
  u8g2_DrawStr(g, x, y, s.c_str());
}

static void centered(u8g2_t* g, int y, const std::string& s) {
  text(g, (W - (int)u8g2_GetStrWidth(g, s.c_str())) / 2, y, s);
}

// How far to scroll through `distance` px: rest at the start, move, rest at
// the end, repeat.
static int scrollOffset(int distance, uint32_t msPerPx, uint32_t elapsed) {
  if (distance <= 0) return 0;
  const uint32_t REST = 1800;
  uint32_t travel = distance * msPerPx;
  uint32_t t = elapsed % (travel + 2 * REST);
  if (t < REST) return 0;
  t -= REST;
  return t < travel ? t / msPerPx : distance;
}

// One line of text, sliding sideways if it doesn't fit. `y` is the baseline.
static void marquee(u8g2_t* g, int x, int y, int w, const std::string& s, uint32_t elapsed) {
  int offset = scrollOffset((int)u8g2_GetStrWidth(g, s.c_str()) - w, 25, elapsed);
  u8g2_SetClipWindow(g, x, y - 11, x + w, y + 3);
  text(g, x - offset, y, s);
  u8g2_SetMaxClipWindow(g);
}

// Word wrap; words longer than a line are split.
static std::vector<std::string> wrap(const std::string& s, size_t cols) {
  std::vector<std::string> lines;
  size_t i = 0;
  while (i < s.size()) {
    if (s[i] == ' ') { i++; continue; }
    size_t n = s.size() - i;
    if (n > cols) {
      size_t space = s.rfind(' ', i + cols);
      n = space != std::string::npos && space > i ? space - i : cols;
    }
    lines.push_back(s.substr(i, n));
    i += n;
  }
  return lines;
}

// A block of wrapped text, sliding upwards if it doesn't fit.
static void paragraph(u8g2_t* g, int x, int top, int w, int rows, const std::string& s, uint32_t elapsed) {
  u8g2_SetFont(g, FONT);
  auto lines = wrap(s, w / CHAR_W);
  int offset = scrollOffset(((int)lines.size() - rows) * LINE_H, 70, elapsed);
  int bottom = top + rows * LINE_H;
  u8g2_SetClipWindow(g, x, top, x + w, bottom);
  for (size_t i = 0; i < lines.size(); i++) {
    int y = top + (int)i * LINE_H - offset;
    if (y > top - LINE_H && y < bottom) text(g, x, y + 9, lines[i]);
  }
  u8g2_SetMaxClipWindow(g);
}

enum class Mood { Sleep, Idle, Busy, Happy, Alert };

// The buddy: a 32x24 block with arms, legs and eyes.
static void buddy(u8g2_t* g, int x, int y, Mood mood, uint32_t now) {
  bool step = now / 250 % 2;
  if (mood == Mood::Busy) y -= step;
  if (mood == Mood::Happy && step) y -= 4;

  u8g2_DrawBox(g, x + 4, y, 24, 18);
  int arm = mood == Mood::Happy ? 3 : mood == Mood::Alert ? 4 : 8;
  u8g2_DrawBox(g, x, y + arm, 4, 5);
  u8g2_DrawBox(g, x + 28, y + arm, 4, 5);
  for (int i = 0; i < 4; i++) {
    int lifted = mood == Mood::Busy && (i % 2 == (int)step) ? 2 : 0;
    u8g2_DrawBox(g, x + 6 + i * 5 + (i > 1 ? 2 : 0), y + 18, 3, 5 - lifted);
  }

  u8g2_SetDrawColor(g, 0);
  bool blink = mood == Mood::Idle && now % 3600 < 150;
  for (int side = 0; side < 2; side++) {
    int ex = x + (side ? 20 : 9), ey = y + 5;
    if (mood == Mood::Sleep || blink) {
      u8g2_DrawBox(g, ex - 1, ey + 3, 5, 1);
    } else if (mood == Mood::Happy) {
      u8g2_DrawLine(g, ex - 1, ey + 3, ex + 1, ey + 1);
      u8g2_DrawLine(g, ex + 1, ey + 1, ex + 3, ey + 3);
      u8g2_DrawLine(g, ex - 1, ey + 4, ex + 1, ey + 2);
      u8g2_DrawLine(g, ex + 1, ey + 2, ex + 3, ey + 4);
    } else if (mood == Mood::Alert) {
      u8g2_DrawBox(g, ex - 1, ey - 1, 5, 7);
    } else {
      static const int8_t LOOK[] = {0, 0, 2, 2, 0, -2, -2, 0};
      int look = mood == Mood::Idle ? LOOK[now / 1200 % 8] : 0;
      u8g2_DrawBox(g, ex + look, ey, 3, 5);
    }
  }
  u8g2_SetDrawColor(g, 1);

  if (mood == Mood::Sleep) {
    u8g2_SetFont(g, u8g2_font_5x7_tr);
    int z = now / 600 % 4;
    if (z > 0) text(g, x + 30, y + 1, "z");
    if (z > 1) text(g, x + 35, y - 4, "Z");
  }
}

static void header(u8g2_t* g, const std::string& left, const std::string& right, uint32_t elapsed) {
  u8g2_SetFont(g, FONT);
  int rw = right.empty() ? 0 : (int)u8g2_GetStrWidth(g, right.c_str());
  if (rw) text(g, W - rw, 10, right);
  u8g2_SetFont(g, FONT_BOLD);
  marquee(g, 0, 11, W - (rw ? rw + 6 : 0), left, elapsed);
  u8g2_DrawHLine(g, 0, HEADER_H, W);
}

static void drawPasskey(u8g2_t* g, const UiModel& m) {
  header(g, "Pairing code", "", 0);
  char code[8];
  snprintf(code, sizeof(code), "%06ld", (long)m.passkey);
  u8g2_SetFont(g, u8g2_font_logisoso22_tn);
  centered(g, 45, code);
  u8g2_SetFont(g, FONT);
  centered(g, 61, "Type it on desktop");
}

static void drawOffline(u8g2_t* g, const UiModel& m) {
  header(g, m.connected ? "Connecting" : "Not connected", "", 0);
  buddy(g, 4, 28, Mood::Sleep, m.now);
  if (m.connected) {
    paragraph(g, 52, 26, 76, 2, "Waiting for Claude", m.now - m.since);
  } else {
    paragraph(g, 52, 20, 76, 3, "Pair with " + m.name, m.now - m.since);
  }
}

static void drawStatus(u8g2_t* g, const UiModel& m) {
  const BuddyState& s = *m.state;
  bool busy = s.running > 0;
  char count[24] = "";
  if (busy) snprintf(count, sizeof(count), "%d/%d", s.running, s.total);
  else if (s.total) snprintf(count, sizeof(count), "%d open", s.total);
  header(g, m.celebrate ? "Done!" : busy ? "Working" : "Idle", count, 0);

  Mood mood = m.celebrate ? Mood::Happy : busy ? Mood::Busy : Mood::Idle;
  buddy(g, 2, 22, mood, m.now);
  paragraph(g, 44, 17, 84, 2, s.msg, m.now - m.since);

  u8g2_SetFont(g, FONT);
  marquee(g, 0, 61, W, s.entry, m.now - m.entrySince);
}

static void drawAttention(u8g2_t* g, const UiModel& m) {
  header(g, "Needs you", "", 0);
  buddy(g, 4, 28, Mood::Alert, m.now);
  paragraph(g, 50, 26, 78, 2, "Answer on desktop", m.now - m.since);
}

static void drawPrompt(u8g2_t* g, const UiModel& m) {
  const BuddyState& s = *m.state;
  uint32_t elapsed = m.now - m.since;
  header(g, s.promptTool.empty() ? "Approve?" : s.promptTool, "", elapsed);
  paragraph(g, 0, 16, W, 3, s.promptHint, elapsed);

  u8g2_DrawBox(g, 0, 52, 62, 12);
  u8g2_DrawFrame(g, 66, 52, 62, 12);
  u8g2_SetFont(g, FONT);
  u8g2_SetDrawColor(g, 0);
  text(g, 10, 61, "Approve");
  u8g2_SetDrawColor(g, 1);
  text(g, 85, 61, "Deny");
}

static void drawSent(u8g2_t* g, const UiModel& m) {
  header(g, m.approved ? "Approved" : "Denied", "", 0);
  buddy(g, (W - 32) / 2, 32, m.approved ? Mood::Happy : Mood::Idle, m.now);
}

static void heart(u8g2_t* g, int x, int y, bool filled) {
  static const uint8_t FULL[] = {0xC6, 0, 0xEF, 1, 0xFF, 1, 0xFF, 1, 0xFE, 0, 0x7C, 0, 0x38, 0, 0x10, 0};
  static const uint8_t HOLLOW[] = {0xC6, 0, 0x29, 1, 0x11, 1, 0x01, 1, 0x82, 0, 0x44, 0, 0x28, 0, 0x10, 0};
  u8g2_DrawXBM(g, x, y, 9, 8, filled ? FULL : HOLLOW);
}

static void drawMood(u8g2_t* g, const UiModel& m) {
  const Stats& s = *m.stats;
  int mood = s.mood();
  header(g, m.displayName, "1/2", m.now - m.since);
  buddy(g, 2, 30, mood >= 3 ? Mood::Happy : mood >= 1 ? Mood::Idle : Mood::Sleep, m.now);

  u8g2_SetFont(g, FONT);
  text(g, 48, 28, "Mood");
  for (int i = 0; i < 4; i++) heart(g, 78 + i * 13, 20, i < mood);
  text(g, 48, 44, "Fed");
  u8g2_DrawFrame(g, 78, 36, 48, 9);
  u8g2_DrawBox(g, 80, 38, s.fed() * 44 / 10, 5);
  text(g, 48, 60, "Level " + std::to_string(s.level()));
}

static std::string shortNumber(uint32_t n) {
  char b[16];
  if (n < 1000) snprintf(b, sizeof(b), "%u", (unsigned)n);
  else if (n < 1000000) snprintf(b, sizeof(b), "%u.%uK", (unsigned)(n / 1000), (unsigned)(n / 100 % 10));
  else snprintf(b, sizeof(b), "%u.%uM", (unsigned)(n / 1000000), (unsigned)(n / 100000 % 10));
  return b;
}

static void drawStats(u8g2_t* g, const UiModel& m) {
  header(g, "Stats", "2/2", 0);
  const struct { const char* label; std::string value; } ROWS[] = {
      {"Approved", std::to_string(m.stats->approved)},
      {"Denied", std::to_string(m.stats->denied)},
      {"Tokens", shortNumber(m.stats->tokens)},
      // Only the desktop knows this one.
      {"Today", m.state->hasTokens ? shortNumber(m.state->tokensToday) : "-"},
  };
  u8g2_SetFont(g, FONT);
  int y = 26;
  for (const auto& row : ROWS) {
    text(g, 0, y, row.label);
    text(g, W - (int)u8g2_GetStrWidth(g, row.value.c_str()), y, row.value);
    y += LINE_H;
  }
}

void uiDraw(u8g2_t* g, const UiModel& m) {
  u8g2_ClearBuffer(g);
  u8g2_SetDrawColor(g, 1);
  u8g2_SetFontMode(g, 1);
  switch (m.screen) {
    case Screen::Passkey:   drawPasskey(g, m); break;
    case Screen::Offline:   drawOffline(g, m); break;
    case Screen::Status:    drawStatus(g, m); break;
    case Screen::Attention: drawAttention(g, m); break;
    case Screen::Prompt:    drawPrompt(g, m); break;
    case Screen::Sent:      drawSent(g, m); break;
    case Screen::Mood:      drawMood(g, m); break;
    case Screen::Stats:     drawStats(g, m); break;
  }
  if (m.invert) {
    u8g2_SetDrawColor(g, 2);  // XOR
    u8g2_DrawBox(g, 0, 0, W, H);
    u8g2_SetDrawColor(g, 1);
  }
}
