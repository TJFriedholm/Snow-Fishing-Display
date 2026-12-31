#include "season.h"

namespace core {
namespace {

// February stops at 28 so a saved date exists in every year.
int daysIn(int month) {
  static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return days[month - 1];
}

bool valid(const MonthDay& d) {
  return d.month >= 1 && d.month <= 12 && d.day >= 1 && d.day <= daysIn(d.month);
}

int key(int month, int day) { return month * 100 + day; }

int wrap(int value, int step, int max) { return (value - 1 + step + max) % max + 1; }

}  // namespace

bool valid(const Seasons& s) { return valid(s.snow_start) && valid(s.fishing_start); }

Mode seasonalMode(const Seasons& s, int month, int day) {
  const int today = key(month, day);
  const int snow = key(s.snow_start.month, s.snow_start.day);
  const int fishing = key(s.fishing_start.month, s.fishing_start.day);
  // Snow season normally wraps past New Year (snow > fishing), but either order
  // works, since both dates can be set to anything on the device.
  const bool is_snow = snow > fishing ? (today >= snow || today < fishing)
                                      : (today >= snow && today < fishing);
  return is_snow ? Mode::Snow : Mode::Fishing;
}

time_t overrideExpiry(time_t now) {
  struct tm t;
  localtime_r(&now, &t);
  if (t.tm_hour >= 3) t.tm_mday += 1;  // mktime fixes up day 32 etc.
  t.tm_hour = 3;
  t.tm_min = t.tm_sec = 0;
  t.tm_isdst = -1;  // let the time zone rules decide
  return mktime(&t);
}

void SeasonEditor::change(int step) {
  MonthDay& d = field_ < 2 ? value_.snow_start : value_.fishing_start;
  if (field_ % 2 == 0) {
    d.month = wrap(d.month, step, 12);
    if (d.day > daysIn(d.month)) d.day = daysIn(d.month);
  } else {
    d.day = wrap(d.day, step, daysIn(d.month));
  }
}

bool SeasonEditor::next() { return ++field_ < 4; }

}  // namespace core
