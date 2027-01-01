#include "protocol.h"

#include <ArduinoJson.h>
#include <string.h>

static constexpr size_t MAX_TEXT = 512;

// The display fonts are ASCII only. Swap common typography for its ASCII
// look-alike and mark anything else with '?', so a command never appears to
// be missing characters.
static std::string asciiText(const char* s, size_t maxLen = MAX_TEXT) {
  std::string out;
  if (!s) return out;
  while (*s) {
    if (out.size() >= maxLen) {
      out.resize(maxLen - 3);
      return out + "...";
    }
    uint8_t c = (uint8_t)*s++;
    if (c < 0x20 || c == 0x7f) { out += ' '; continue; }
    if (c < 0x80) { out += (char)c; continue; }

    uint32_t cp = c >= 0xf0 ? c & 0x07 : c >= 0xe0 ? c & 0x0f : c & 0x1f;
    while (((uint8_t)*s & 0xc0) == 0x80) cp = cp << 6 | ((uint8_t)*s++ & 0x3f);
    switch (cp) {
      case 0x00a0: out += ' '; break;
      case 0x00b7: case 0x2022: out += '*'; break;
      case 0x2013: case 0x2014: case 0x2212: out += '-'; break;
      case 0x2018: case 0x2019: out += '\''; break;
      case 0x201c: case 0x201d: out += '"'; break;
      case 0x2026: out += "..."; break;
      case 0x2192: out += "->"; break;
      default: out += '?';
    }
  }
  return out;
}

static std::string toLine(const JsonDocument& doc) {
  std::string s;
  serializeJson(doc, s);
  s += '\n';
  return s;
}

static void handleCommand(const char* cmd, JsonDocument& doc, const DeviceInfo& dev, MsgResult& r) {
  JsonDocument ack;
  ack["ack"] = cmd;
  ack["ok"] = true;
  ack["n"] = 0;

  if (!strcmp(cmd, "status")) {
    JsonObject data = ack["data"].to<JsonObject>();
    data["name"] = dev.name;
    data["sec"] = dev.secure;
    data["sys"]["up"] = dev.uptimeS;
    data["sys"]["heap"] = dev.freeHeap;
    data["stats"]["appr"] = dev.approved;
    data["stats"]["deny"] = dev.denied;
    data["stats"]["vel"] = dev.replyS;
    data["stats"]["lvl"] = dev.level;
  } else if (!strcmp(cmd, "name")) {
    r.newName = asciiText(doc["name"], 20);
    ack["ok"] = !r.newName.empty();
  } else if (!strcmp(cmd, "unpair")) {
    r.unpair = true;
  } else if (strcmp(cmd, "owner")) {
    // Folder pushes aren't supported. Staying silent is how the protocol says
    // so: the desktop times out and tells the user.
    return;
  }
  r.reply = toLine(ack);
}

static void applySnapshot(JsonDocument& doc, BuddyState& st) {
  st.total = doc["total"] | st.total;
  st.running = doc["running"] | st.running;
  st.waiting = doc["waiting"] | st.waiting;
  if (doc["tokens"].is<uint32_t>()) {
    st.hasTokens = true;
    st.tokens = doc["tokens"];
  }
  st.tokensToday = doc["tokens_today"] | st.tokensToday;
  if (doc["msg"].is<const char*>()) st.msg = asciiText(doc["msg"]);
  if (doc["entries"].is<JsonArray>()) st.entry = asciiText(doc["entries"][0]);

  // No prompt in a snapshot means nothing is pending any more.
  st.promptId = doc["prompt"]["id"] | "";
  st.promptTool = asciiText(doc["prompt"]["tool"]);
  st.promptHint = asciiText(doc["prompt"]["hint"]);
}

MsgResult handleLine(const char* line, size_t len, const DeviceInfo& dev, BuddyState& state) {
  MsgResult r;
  JsonDocument doc;
  if (deserializeJson(doc, line, len) || !doc.is<JsonObject>()) return r;

  if (const char* cmd = doc["cmd"]) {
    r.kind = MsgKind::Command;
    handleCommand(cmd, doc, dev, r);
  } else if (const char* evt = doc["evt"]) {
    // Events carry no prompt field; they must not clear a pending one.
    r.kind = strcmp(evt, "turn") ? MsgKind::Other : MsgKind::Turn;
  } else if (doc["time"].is<JsonArray>()) {
    r.kind = MsgKind::Other;  // no clock on this device
  } else {
    r.kind = MsgKind::Snapshot;
    applySnapshot(doc, state);
  }
  return r;
}

std::string permissionReply(const std::string& promptId, bool approve) {
  JsonDocument doc;
  doc["cmd"] = "permission";
  doc["id"] = promptId;
  doc["decision"] = approve ? "once" : "deny";
  return toLine(doc);
}

bool LineReader::feed(char c) {
  if (done_) { line.clear(); done_ = false; }
  if (c == '\n' || c == '\r') {
    bool ok = !overflow_ && !line.empty();
    overflow_ = false;
    done_ = true;
    return ok;
  }
  if (line.size() < MAX_LINE) line += c;
  else overflow_ = true;
  return false;
}
