// Which screen to show, and the on-device editor for the switch dates.
#pragma once
#include <stdint.h>
#include <time.h>

namespace core {

enum class Mode : uint8_t { Snow, Fishing };

struct MonthDay {
  uint8_t month;  // 1-12
  uint8_t day;    // 1-31
};

struct Seasons {
  MonthDay snow_start{11, 1};
  MonthDay fishing_start{5, 1};
};

bool valid(const Seasons& s);
Mode seasonalMode(const Seasons& s, int month, int day);

// The next 3 AM local time: when a button override ends.
time_t overrideExpiry(time_t now);

// Four fields, edited one at a time: snow month, snow day, fishing month, day.
class SeasonEditor {
 public:
  explicit SeasonEditor(const Seasons& start) : value_(start) {}
  void change(int step);  // -1 or +1, wrapping
  bool next();            // go to the next field; false after the last one
  int field() const { return field_; }
  const Seasons& value() const { return value_; }

 private:
  Seasons value_;
  int field_ = 0;
};

}  // namespace core
