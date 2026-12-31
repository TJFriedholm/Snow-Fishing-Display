#include "layout.h"

#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <stdarg.h>
#include <stdio.h>

#include "big_font.h"

namespace core {
namespace {

const GFXfont* const kSmall = &FreeSans9pt7b;
const GFXfont* const kSmallBold = &FreeSansBold9pt7b;
const GFXfont* const kMedium = &FreeSans12pt7b;
const GFXfont* const kMediumBold = &FreeSansBold12pt7b;
const GFXfont* const kLarge = &FreeSansBold18pt7b;

constexpr int kHeader = 38;
constexpr int kColumn = kWidth / kLocations;
constexpr int kPad = 14;

// How old a value may be before it is flagged.
constexpr long kReportStale = 3 * 3600;
constexpr long kFlowStale = 6 * 3600;
constexpr long kTempStale = 6 * 3600;
constexpr long kDepthStale = 26 * 3600;  // some stations report once a day

// ---- text helpers. All y values are the text baseline. ----

int textWidth(Adafruit_GFX& g, const GFXfont* font, const char* text) {
  int16_t x, y;
  uint16_t w, h;
  g.setFont(font);
  g.getTextBounds(text, 0, 0, &x, &y, &w, &h);
  return x + w;
}

int text(Adafruit_GFX& g, int x, int y, const GFXfont* font, const char* s,
         uint16_t color = kBlack) {
  g.setFont(font);
  g.setTextColor(color);
  g.setCursor(x, y);
  g.print(s);
  return g.getCursorX();
}

void textRight(Adafruit_GFX& g, int right, int y, const GFXfont* font, const char* s,
               uint16_t color = kBlack) {
  text(g, right - textWidth(g, font, s), y, font, s, color);
}

void textCenter(Adafruit_GFX& g, int center, int y, const GFXfont* font, const char* s,
                uint16_t color = kBlack) {
  text(g, center - textWidth(g, font, s) / 2, y, font, s, color);
}

// A small formatted string that lives on the stack, like a one-line printf.
struct Text {
  char s[64];
  explicit Text(const char* format, ...) __attribute__((format(printf, 2, 3))) {
    va_list args;
    va_start(args, format);
    vsnprintf(s, sizeof s, format, args);
    va_end(args);
  }
  operator const char*() const { return s; }
};

// White text on a black box, for anything that needs attention.
void tag(Adafruit_GFX& g, int x, int y, const char* s) {
  g.fillRect(x, y - 16, textWidth(g, kSmallBold, s) + 12, 22, kBlack);
  text(g, x + 6, y, kSmallBold, s, kWhite);
}

// ---- value formatting ----

Text whole(float v) { return isnan(v) ? Text("--") : Text("%ld", lroundf(v)); }

// Adds the thousands comma that printf cannot.
Text feet(int v) {
  return v >= 1000 ? Text("%d,%03d ft", v / 1000, v % 1000) : Text("%d ft", v);
}

// "+3", "-3" or "0" (printf's "%+ld" would give "+0").
Text change(float v) {
  if (isnan(v)) return Text("--");
  const long n = lroundf(v);
  return n == 0 ? Text("0") : Text("%+ld", n);
}

Text snowRange(const Range& r) {
  if (isnan(r.lo) || isnan(r.hi)) return Text("--");
  const long lo = lroundf(r.lo), hi = lroundf(r.hi);
  if (hi == 0) return Text(r.hi >= 0.1f ? "<1" : "0");
  return lo == hi ? Text("%ld", lo) : Text("%ld-%ld", lo, hi);
}

Text clock(time_t t, bool with_day) {
  struct tm tm;
  localtime_r(&t, &tm);
  char s[24];
  strftime(s, sizeof s, with_day ? "%a %b %d, %I:%M %p" : "%I %p", &tm);
  // %I gives "07"; drop the zero that starts the hour.
  char* hour = with_day ? s + 12 : s;
  if (*hour == '0') memmove(hour, hour + 1, strlen(hour));
  return Text("%s", s);
}

// "at 7 AM" normally, or a black "OLD: Dec 30, 7 AM" tag once past the limit.
void asOf(Adafruit_GFX& g, int x, int y, time_t at, time_t now, long limit) {
  if (at == 0) return;
  if (now - at <= limit) {
    text(g, x, y, kSmall, Text("at %s", clock(at, false).s));
    return;
  }
  struct tm tm;
  localtime_r(&at, &tm);
  char s[24];
  strftime(s, sizeof s, "OLD: %b %d", &tm);
  tag(g, x, y, s);
}

// ---- shared pieces ----

void header(Adafruit_GFX& g, const char* title, const Report& r, time_t now) {
  g.fillRect(0, 0, kWidth, kHeader, kBlack);
  text(g, kPad, 27, kMediumBold, title, kWhite);
  const bool stale = now - r.generated_at > kReportStale;
  const Text when("%s %s", stale ? "NOT UPDATING - last update" : "Updated",
                  clock(r.generated_at, true).s);
  if (stale) {
    const int w = textWidth(g, kSmallBold, when) + 16;
    g.fillRect(kWidth - kPad - w, 7, w, 24, kWhite);
    textRight(g, kWidth - kPad - 8, 25, kSmallBold, when);
  } else {
    textRight(g, kWidth - kPad, 25, kSmall, when, kWhite);
  }
}

void columnLines(Adafruit_GFX& g) {
  for (int i = 1; i < kLocations; i++)
    g.drawFastVLine(i * kColumn, kHeader + 12, 452 - kHeader - 12, kBlack);
}

int degreesF(Adafruit_GFX& g, int x, int y, const GFXfont* font, const char* value) {
  const int end = text(g, x, y, font, value);
  g.drawCircle(end + 4, y - 14, 3, kBlack);
  g.drawCircle(end + 4, y - 14, 2, kBlack);
  return text(g, end + 9, y, font, "F");
}

// ---- snow ----

void snowBars(Adafruit_GFX& g, int x, const SnowSpot& s) {
  constexpr int kBase = 422, kTall = 72, kStep = 48, kBar = 28;
  float top = 6;  // at least a 6 inch scale, so a dusting looks like a dusting
  for (const SnowDay& d : s.days)
    if (!isnan(d.snow.hi)) top = fmaxf(top, d.snow.hi);
  for (int i = 0; i < kSnowDays; i++) {
    const SnowDay& d = s.days[i];
    const int left = x + i * kStep + (kStep - kBar) / 2;
    const int center = left + kBar / 2;
    int hi = 0;
    if (!isnan(d.snow.hi)) {
      hi = lroundf(d.snow.hi / top * kTall);
      const int lo = lroundf(d.snow.lo / top * kTall);
      // Solid up to the low forecast, outlined up to the high one.
      if (hi > 0) g.drawRect(left, kBase - hi, kBar, hi, kBlack);
      if (lo > 0) g.fillRect(left, kBase - lo, kBar, lo, kBlack);
    }
    textCenter(g, center, kBase - hi - 5, kSmall, snowRange(d.snow));
    textCenter(g, center, kBase + 18, kSmall, d.label);
  }
  g.drawFastHLine(x, kBase, kSnowDays * kStep, kBlack);
}

void snowColumn(Adafruit_GFX& g, int left, const SnowSpot& s, time_t now) {
  const int x = left + kPad;
  const int right = left + kColumn - kPad;
  text(g, x, 72, kLarge, s.name);
  text(g, x, 94, kSmall, Text("%s, %s", s.station, feet(s.elevation_ft).s));

  int end = text(g, x, 158, &BigNumbers, whole(s.depth_in));
  text(g, end + 6, 158, kMedium, "in");
  if (!isnan(s.temp_f)) {
    const Text temp = whole(s.temp_f);
    const int w = textWidth(g, kLarge, temp) + 9 + textWidth(g, kLarge, "F");
    degreesF(g, right - w, 130, kLarge, temp);
    if (now - s.temp_at > kTempStale) {
      textRight(g, right, 158, kSmallBold, "OLD");
    } else {
      textRight(g, right, 152, kSmall, s.temp_station);
    }
  }

  end = text(g, x, 184, kSmallBold, Text("24 h: %s in", change(s.depth_change_24h_in).s));
  asOf(g, end + 10, 184, s.depth_at, now, kDepthStale);
  if (s.second_station[0])
    text(g, x, 206, kSmall,
         Text("%s in at %s", whole(s.second_depth_in).s, feet(s.second_elevation_ft).s));

  g.drawFastHLine(x, 220, kColumn - 2 * kPad, kBlack);
  text(g, x, 240, kSmall, "Next 24 h");
  end = text(g, x, 270, kLarge, snowRange(s.next24_in));
  text(g, end + 5, 270, kSmall, "in");
  const int mid = x + (kColumn - 2 * kPad) / 2 + 4;
  text(g, mid, 240, kSmall, "Next 72 h");
  end = text(g, mid, 270, kLarge, snowRange(s.next72_in));
  text(g, end + 5, 270, kSmall, "in");
  text(g, x, 300, kSmall, Text("Gusts to %s mph", whole(s.gust_mph).s));

  snowBars(g, x, s);
}

// ---- fishing ----

// Past days solid, forecast days dashed, "today" marked with a dot.
void flowChart(Adafruit_GFX& g, int x, const RiverSpot& r) {
  constexpr int kTop = 340, kBase = 436, kPoints = 2 * kFlowPoints;
  const int width = kColumn - 2 * kPad;
  float v[kPoints], lo = INFINITY, hi = -INFINITY;
  bool any_forecast = false;
  for (int i = 0; i < kPoints; i++) {
    v[i] = i < kFlowPoints ? r.past_cfs[i] : r.forecast_cfs[i - kFlowPoints];
    if (isnan(v[i])) continue;
    lo = fminf(lo, v[i]);
    hi = fmaxf(hi, v[i]);
    any_forecast |= i >= kFlowPoints;
  }
  text(g, x, 322, kSmall, any_forecast ? "Past week and forecast" : "Past week");
  if (lo > hi) {
    text(g, x, 390, kSmall, "No flow history");
    return;
  }
  // Pad the scale so a steady river draws as a steady line, not as noise.
  const float min_span = fmaxf(10.0f, hi * 0.25f);
  const float mid = (lo + hi) / 2, span = fmaxf(hi - lo, min_span);
  const float bottom = fmaxf(0.0f, mid - span / 2);
  const int points = any_forecast ? kPoints : kFlowPoints;
  auto px = [&](int i) { return x + 4 + i * (width - 8) / (points - 1); };
  auto py = [&](float f) { return kBase - lroundf((f - bottom) / span * (kBase - kTop)); };

  int dash = 0;  // carries on across days so the dashes stay even
  for (int i = 1; i < points; i++) {
    if (isnan(v[i]) || isnan(v[i - 1])) continue;
    const int x0 = px(i - 1), y0 = py(v[i - 1]), x1 = px(i), y1 = py(v[i]);
    if (i < kFlowPoints) {
      for (int t = 0; t < 3; t++) g.drawLine(x0, y0 + t, x1, y1 + t, kBlack);
    } else {
      const int steps = lroundf(hypotf(x1 - x0, y1 - y0));
      for (int s = 0; s < steps; s++, dash++)
        if ((dash / 5) % 2 == 0)
          g.fillRect(x0 + (x1 - x0) * s / steps, y0 + (y1 - y0) * s / steps, 2, 2, kBlack);
    }
  }
  if (any_forecast) {
    for (int y = kTop; y < kBase; y += 6) g.drawFastVLine(px(kFlowPoints - 1), y, 2, kBlack);
    textCenter(g, px(kFlowPoints - 1), kBase + 24, kSmall, "now");
  }
  g.drawFastHLine(x, kBase + 6, width, kBlack);
  text(g, x, kBase + 24, kSmall, Text("low %s", whole(lo).s));
  textRight(g, x + width, kBase + 24, kSmall, Text("high %s", whole(hi).s));
}

void riverColumn(Adafruit_GFX& g, int left, const RiverSpot& r, time_t now) {
  const int x = left + kPad;
  text(g, x, 72, kLarge, r.name);
  text(g, x, 94, kSmall, r.place);

  int end = text(g, x, 158, &BigNumbers, whole(r.flow_cfs));
  text(g, end + 6, 158, kMedium, "cfs");

  if (r.flow_is_forecast) {
    tag(g, x, 184, "FORECAST: gauge behind");
  } else {
    end = text(g, x, 184, kSmall, "Measured ");
    asOf(g, end, 184, r.flow_at, now, kFlowStale);
  }

  text(g, x, 210, kSmallBold,
       Text("24 h: %s%%   7 day: %s%%", change(r.change_24h_pct).s, change(r.change_7d_pct).s));
  if (!isnan(r.median_cfs))
    text(g, x, 232, kSmall, Text("Usual for the date: %s", whole(r.median_cfs).s));
  if (r.second_place[0])
    text(g, x, 254, kSmall, Text("%s: %s cfs", r.second_place, whole(r.second_flow_cfs).s));

  if (!isnan(r.water_temp_f)) {
    end = text(g, x, 282, kMediumBold, "Water ");
    end = degreesF(g, end, 282, kMediumBold, whole(r.water_temp_f));
    if (r.water_temp_place[0]) text(g, end + 8, 282, kSmall, Text("at %s", r.water_temp_place));
  } else {
    end = text(g, x, 282, kMedium, Text("Air %s to ", whole(r.air_lo_f).s));
    degreesF(g, end, 282, kMedium, whole(r.air_hi_f));
  }
  if (r.release_changed)
    tag(g, left + kColumn - kPad - 12 - textWidth(g, kSmallBold, "SHIFT"), 184, "SHIFT");
  g.drawFastHLine(x, 300, kColumn - 2 * kPad, kBlack);
  flowChart(g, x, r);
}

void begin(Adafruit_GFX& g) {
  g.fillScreen(kWhite);
  g.setTextWrap(false);
  g.setTextSize(1);
}

}  // namespace

void drawReport(Adafruit_GFX& g, const Report& r, Mode mode, time_t now) {
  begin(g);
  header(g, mode == Mode::Snow ? "SNOW" : "FISHING", r, now);
  columnLines(g);
  for (int i = 0; i < kLocations; i++) {
    if (mode == Mode::Snow) {
      snowColumn(g, i * kColumn, r.snow[i], now);
    } else {
      riverColumn(g, i * kColumn, r.rivers[i], now);
    }
  }
  if (mode == Mode::Snow)
    textCenter(g, kWidth / 2, 474, kSmall,
               "Bars: solid = low forecast, outline = high.   Forecasts: NWS and Open-Meteo.com");
}

void drawSettings(Adafruit_GFX& g, const SeasonEditor& editor) {
  static const char* const kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  begin(g);
  g.fillRect(0, 0, kWidth, kHeader, kBlack);
  text(g, kPad, 27, kMediumBold, "SEASON DATES", kWhite);

  const Seasons& s = editor.value();
  const MonthDay dates[] = {s.snow_start, s.fishing_start};
  const char* const names[] = {"Snow starts", "Fishing starts"};
  for (int row = 0; row < 2; row++) {
    const int y = 170 + row * 100;
    text(g, 130, y, kLarge, names[row]);
    const Text parts[] = {Text("%s", kMonths[dates[row].month - 1]),
                          Text("%d", dates[row].day)};
    for (int part = 0; part < 2; part++) {
      const int x = 430 + part * 130;
      const bool selected = editor.field() == row * 2 + part;
      if (selected) g.fillRect(x, y - 42, 110, 60, kBlack);
      else g.drawRect(x, y - 42, 110, 60, kBlack);
      textCenter(g, x + 55, y, kLarge, parts[part], selected ? kWhite : kBlack);
    }
  }
  textCenter(g, kWidth / 2, 370, kMedium, "Left / Right: change      Refresh: next, then save");
  textCenter(g, kWidth / 2, 410, kSmall, "Closes without saving after 60 seconds");
}

void drawMessage(Adafruit_GFX& g, const char* title, const char* detail) {
  begin(g);
  textCenter(g, kWidth / 2, 225, kLarge, title);
  textCenter(g, kWidth / 2, 265, kMedium, detail);
}

}  // namespace core
