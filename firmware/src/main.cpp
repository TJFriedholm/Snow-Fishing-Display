// Snow and fishing display for the Seeed reTerminal E1001.
//
//   Left     show snow            } until 3 AM, then back to the season's screen
//   Right    show fishing         }
//   Refresh  tap: fetch now       hold 1 s: edit the season dates
#include <Arduino.h>
#include <Preferences.h>

#include "button.h"
#include "config.h"
#include "layout.h"
#include "net.h"
#include "screen.h"
#include "pins.h"
#include "season.h"

namespace {

Button refresh_button(kButtonRefresh);
Button left_button(kButtonLeft);
Button right_button(kButtonRight);

core::Report report;  // generated_at == 0 until the first download
core::Seasons seasons;
core::Mode override_mode = core::Mode::Snow;
time_t override_until = 0;

unsigned long last_attempt = 0;
unsigned long wait_ms = 0;
unsigned long retry_ms = kFirstRetryMs;

// Settings live in the chip's flash and survive power loss and reflashing.
void loadSeasons() {
  Preferences saved;
  saved.begin("display", /*readOnly=*/true);
  core::Seasons s;
  if (saved.getBytes("seasons", &s, sizeof s) == sizeof s && core::valid(s)) seasons = s;
  saved.end();
}

void saveSeasons() {
  Preferences saved;
  saved.begin("display", /*readOnly=*/false);
  saved.putBytes("seasons", &seasons, sizeof seasons);
  saved.end();
}

void redraw() {
  if (report.generated_at == 0) return;  // keep whatever message is showing
  const time_t now = time(nullptr);
  core::Mode mode = override_mode;
  if (now >= override_until) {
    struct tm t;
    localtime_r(&now, &t);
    mode = core::seasonalMode(seasons, t.tm_mon + 1, t.tm_mday);
  }
  core::drawReport(screen::canvas(), report, mode, now);
  screen::show();
}

void message(const char* title, const char* detail) {
  core::drawMessage(screen::canvas(), title, detail);
  screen::show();
}

void update() {
  const char* error = net::fetch(report);
  last_attempt = millis();
  if (error) {
    wait_ms = retry_ms;
    retry_ms = min(retry_ms * 2, kPollMs);
    Serial.printf("%s; trying again in %lu s\n", error, wait_ms / 1000);
    // Once there is a report, keep showing it; its own age marks it stale.
    if (report.generated_at == 0) message("Starting up", error);
  } else {
    wait_ms = kPollMs;
    retry_ms = kFirstRetryMs;
  }
  redraw();
}

void choose(core::Mode mode) {
  if (!net::clockIsSet()) return;
  override_mode = mode;
  override_until = core::overrideExpiry(time(nullptr));
  redraw();
}

// Runs until the dates are saved or nobody has pressed anything for a minute.
void editSeasons() {
  core::SeasonEditor editor(seasons);
  bool quick = false;  // first draw is a full refresh, then fast ones
  unsigned long last_press = millis();
  bool changed = true;
  while (millis() - last_press < kSettingsTimeoutMs) {
    if (changed) {
      core::drawSettings(screen::canvas(), editor);
      screen::show(quick);
      quick = true;
      changed = false;
    }
    const int step = right_button.pressed() - left_button.pressed();
    if (step != 0) {
      editor.change(step);
      changed = true;
    }
    if (refresh_button.pressed()) {
      changed = true;
      if (!editor.next()) {
        seasons = editor.value();
        saveSeasons();
        override_until = 0;  // show the effect of the new dates right away
        break;
      }
    }
    if (changed) last_press = millis();
    delay(5);
  }
  if (report.generated_at == 0) message("Starting up", "Waiting for data");
  redraw();
}

bool heldDown(const Button& button) {
  const unsigned long start = millis();
  while (button.down()) {
    if (millis() - start >= kHoldMs) return true;
    delay(5);
  }
  return false;
}

}  // namespace

void setup() {
  Serial.begin(115200);
  refresh_button.begin();
  left_button.begin();
  right_button.begin();
  loadSeasons();
  screen::begin();
  net::begin();
  for (int i = 0; i < 150 && !net::clockIsSet(); i++) delay(100);
  update();
}

void loop() {
  if (left_button.pressed()) choose(core::Mode::Snow);
  if (right_button.pressed()) choose(core::Mode::Fishing);
  if (refresh_button.pressed()) {
    if (heldDown(refresh_button)) editSeasons();
    else update();
  }
  // Subtracting first keeps this right when millis() wraps after 49 days.
  if (millis() - last_attempt >= wait_ms) update();

  // Catches 3 AM, midnight season changes and data going stale between
  // downloads. Cheap: the panel is only touched if the picture changed.
  static unsigned long last_check = 0;
  if (millis() - last_check >= 60000) {
    last_check = millis();
    redraw();
  }
  delay(5);
}
