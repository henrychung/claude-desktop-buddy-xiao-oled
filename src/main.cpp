// Claude Desktop Buddy for the Seeed XIAO ESP32-S3, a 0.96" SPI OLED and two
// buttons. Speaks the protocol in REFERENCE.md.
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <U8g2lib.h>
#include <esp_mac.h>

#include "ble_bridge.h"
#include "pager.h"
#include "pins.h"
#include "protocol.h"
#include "stats.h"
#include "ui.h"

static constexpr uint32_t FRAME_MS = 40;
static constexpr uint32_t LINK_TIMEOUT_MS = 30000;
static constexpr uint32_t FLASH_PERIOD_MS = 1000;
static constexpr uint32_t FLASH_ON_MS = 300;
static constexpr uint32_t CELEBRATE_MS = 3000;
// A press only counts once the prompt has been on screen this long, so one
// meant for the previous prompt can't answer a new one.
static constexpr uint32_t PROMPT_ARM_MS = 500;
// If the desktop still lists a prompt this long after we answered it, the
// answer got lost: offer it again.
static constexpr uint32_t RESEND_MS = 5000;
static constexpr uint32_t DIM_AFTER_MS = 60000;

#ifdef OLED_SH1106
static U8G2_SH1106_128X64_NONAME_F_4W_HW_SPI oled(U8G2_R0, PIN_OLED_CS, PIN_OLED_DC, PIN_OLED_RST);
#else
static U8G2_SSD1306_128X64_NONAME_F_4W_HW_SPI oled(U8G2_R0, PIN_OLED_CS, PIN_OLED_DC, PIN_OLED_RST);
#endif

// The 0.1 uF capacitor removes most contact bounce; this catches the rest.
class Button {
 public:
  explicit Button(uint8_t pin) : pin_(pin) {}
  void begin() { pinMode(pin_, INPUT_PULLUP); }
  // True once per press.
  bool pressed(uint32_t now) {
    bool down = digitalRead(pin_) == LOW;
    if (down != raw_) { raw_ = down; changedMs_ = now; }
    if (raw_ == stable_ || now - changedMs_ < 15) return false;
    stable_ = raw_;
    return stable_;
  }
  bool down() const { return stable_; }

 private:
  uint8_t pin_;
  bool raw_ = false, stable_ = false;
  uint32_t changedMs_ = 0;
};

static Button btnApprove(PIN_APPROVE), btnDeny(PIN_DENY);
static Preferences prefs;
static LineReader usbLine, bleLine;

static BuddyState state;
static std::string btName;       // fixed; what the desktop's scan list shows
static std::string displayName;  // can be changed from the desktop
static Stats stats;
static Pager pager;

static bool     live = false;    // heard from the desktop recently
static uint32_t lastRxMs = 0;
static uint32_t celebrateUntil = 0;
static uint32_t promptMs = 0;    // when the current prompt appeared
static bool     answered = false, answeredYes = false;
static uint32_t answeredMs = 0;
static uint32_t msgMs = 0, entryMs = 0;
static uint32_t activityMs = 0;  // for dimming

static bool sendAll(const std::string& s) {
  // USB is a second transport, handy for testing without the desktop app.
  Serial.write((const uint8_t*)s.data(), s.size());
  bool viaBle = bleWrite(s.data(), s.size());
  return viaBle || Serial;
}

static void onLine(const std::string& line, uint32_t now) {
  DeviceInfo dev;
  dev.name = displayName;
  dev.secure = bleSecure();
  dev.uptimeS = now / 1000;
  dev.freeHeap = ESP.getFreeHeap();
  dev.approved = stats.approved;
  dev.denied = stats.denied;
  dev.replyS = stats.medianReplyS();
  dev.level = stats.level();

  const BuddyState before = state;
  MsgResult r = handleLine(line.data(), line.size(), dev, state);
  if (r.kind == MsgKind::Ignored) return;
  live = true;
  lastRxMs = now;

  if (!r.reply.empty()) sendAll(r.reply);
  if (!r.newName.empty()) {
    displayName = r.newName;
    prefs.putString("name", displayName.c_str());
  }
  if (r.unpair) bleClearBonds();

  if (r.kind == MsgKind::Turn) {
    celebrateUntil = now + CELEBRATE_MS;
    activityMs = now;
  }
  if (r.kind != MsgKind::Snapshot) return;

  // Saved once per 5K tokens rather than on every message, to spare the flash.
  if (state.hasTokens && stats.onDesktopTokens(state.tokens)) prefs.putUInt("tok", stats.tokens);

  bool lost = answered && now - answeredMs > RESEND_MS;
  if (state.promptId != before.promptId || (lost && !state.promptId.empty())) {
    promptMs = now;
    answered = false;
  }
  if (state.msg != before.msg) msgMs = now;
  if (state.entry != before.entry) entryMs = now;
  if (state.msg != before.msg || state.entry != before.entry ||
      state.running != before.running || state.total != before.total) {
    activityMs = now;
  }
}

static void pollInput(uint32_t now) {
  while (Serial.available()) {
    if (usbLine.feed((char)Serial.read())) onLine(usbLine.line, now);
  }
  for (int c; (c = bleRead()) >= 0;) {
    if (bleLine.feed((char)c)) onLine(bleLine.line, now);
  }

  static bool wasConnected = false;
  bool connected = bleConnected();
  bool dropped = wasConnected && !connected;
  if (connected != wasConnected) activityMs = now;
  wasConnected = connected;

  // Forget everything when the link dies, so a stale prompt can't be answered.
  if (live && (dropped || now - lastRxMs > LINK_TIMEOUT_MS)) {
    live = false;
    answered = false;
    celebrateUntil = 0;
    state = BuddyState();
    activityMs = now;
  }
}

static Screen mainScreen() {
  if (blePasskey() >= 0) return Screen::Passkey;
  if (!live) return Screen::Offline;
  if (!state.promptId.empty()) return answered ? Screen::Sent : Screen::Prompt;
  if (state.waiting > 0) return Screen::Attention;
  return Screen::Status;
}

// The extra pages only ever cover the quiet screens.
static bool pagesAllowed(Screen main) { return main == Screen::Status || main == Screen::Offline; }

static Screen pickScreen() {
  Screen main = mainScreen();
  if (!pager.page() || !pagesAllowed(main)) return main;
  return pager.page() == 1 ? Screen::Mood : Screen::Stats;
}

static void answer(bool approve, uint32_t now) {
  if (!sendAll(permissionReply(state.promptId, approve))) return;
  answered = true;
  answeredYes = approve;
  answeredMs = now;
  if (approve) {
    stats.onApprove((now - promptMs) / 1000);
    prefs.putUInt("appr", stats.approved);
    prefs.putBytes("reply", stats.replyS, stats.replyCount * sizeof(stats.replyS[0]));
  } else {
    stats.onDeny();
    prefs.putUInt("deny", stats.denied);
  }
}

static void pollButtons(uint32_t now) {
  bool yes = btnApprove.pressed(now);
  bool no = btnDeny.pressed(now);
  Screen main = mainScreen();
  pager.update(now, yes, btnApprove.down(), no, pagesAllowed(main));
  if (!yes && !no) return;
  activityMs = now;
  if (main != Screen::Prompt || now - promptMs < PROMPT_ARM_MS) return;
  answer(yes && !no, now);  // both at once: deny
}

static void render(uint32_t now) {
  static Screen last = Screen::Offline;
  static uint32_t screenMs = 0;
  static bool dimmed = false;

  Screen screen = pickScreen();
  if (screen != last) { last = screen; screenMs = now; }

  bool alert = screen == Screen::Prompt || screen == Screen::Attention;
  uint32_t alertMs = screen == Screen::Prompt ? promptMs : screenMs;
  bool flash = alert && (now - alertMs) % FLASH_PERIOD_MS < FLASH_ON_MS;
  digitalWrite(PIN_LED, flash ? LED_ON : LED_OFF);

  // OLEDs burn in: dim when nothing has happened for a while.
  if (alert || screen == Screen::Passkey) activityMs = now;
  bool dim = now - activityMs > DIM_AFTER_MS;
  if (dim != dimmed) { dimmed = dim; oled.setContrast(dim ? 1 : 200); }

  UiModel m;
  m.screen = screen;
  m.state = &state;
  m.stats = &stats;
  m.name = btName;
  m.displayName = displayName;
  m.passkey = blePasskey();
  m.connected = bleConnected();
  m.celebrate = (int32_t)(celebrateUntil - now) > 0 && celebrateUntil;
  m.approved = answeredYes;
  m.invert = flash;
  m.now = now;
  m.since = screen == Screen::Prompt ? promptMs : screen == Screen::Status ? msgMs : screenMs;
  m.entrySince = entryMs;
  uiDraw(oled.getU8g2(), m);
  oled.sendBuffer();
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LED_OFF);
  btnApprove.begin();
  btnDeny.begin();

  Serial.setRxBufferSize(4096);
  Serial.setTxTimeoutMs(0);  // never wait for a computer that isn't listening
  Serial.begin(115200);

  oled.setBusClock(8000000);
  oled.begin();
  oled.setContrast(200);

  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_BT);
  char name[16];
  snprintf(name, sizeof(name), "Claude-%02X%02X", mac[4], mac[5]);
  btName = name;

  prefs.begin("buddy");
  displayName = prefs.getString("name", name).c_str();
  stats.approved = prefs.getUInt("appr", 0);
  stats.denied = prefs.getUInt("deny", 0);
  stats.tokens = prefs.getUInt("tok", 0);
  stats.replyCount = prefs.getBytes("reply", stats.replyS, sizeof(stats.replyS)) / sizeof(stats.replyS[0]);

  render(millis());
  bleInit(name);
}

void loop() {
  static uint32_t lastFrameMs = 0;
  uint32_t now = millis();
  pollInput(now);
  pollButtons(now);
  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    render(now);
  }
  delay(2);
}
