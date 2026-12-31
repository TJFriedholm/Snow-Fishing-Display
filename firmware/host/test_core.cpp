// Unit tests for the parts of the firmware that do not need the device.
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#include "layout.h"
#include "parse.h"
#include "season.h"

using namespace core;

static int failures = 0;
#define CHECK(condition)                                                    \
  do {                                                                      \
    if (!(condition)) {                                                     \
      std::cerr << "FAIL line " << __LINE__ << ": " #condition "\n";        \
      failures++;                                                           \
    }                                                                       \
  } while (0)

static time_t local(int y, int mo, int d, int h, int mi) {
  struct tm t = {};
  t.tm_year = y - 1900, t.tm_mon = mo - 1, t.tm_mday = d, t.tm_hour = h, t.tm_min = mi;
  t.tm_isdst = -1;
  return mktime(&t);
}

static void seasons() {
  const Seasons s;  // Nov 1 / May 1
  CHECK(seasonalMode(s, 12, 31) == Mode::Snow);
  CHECK(seasonalMode(s, 1, 1) == Mode::Snow);
  CHECK(seasonalMode(s, 4, 30) == Mode::Snow);
  CHECK(seasonalMode(s, 5, 1) == Mode::Fishing);
  CHECK(seasonalMode(s, 10, 31) == Mode::Fishing);
  CHECK(seasonalMode(s, 11, 1) == Mode::Snow);
  Seasons same_year;
  same_year.snow_start = {1, 5};
  same_year.fishing_start = {4, 1};
  CHECK(seasonalMode(same_year, 1, 4) == Mode::Fishing);
  CHECK(seasonalMode(same_year, 2, 1) == Mode::Snow);
  CHECK(seasonalMode(same_year, 12, 1) == Mode::Fishing);
  Seasons bad;
  bad.snow_start = {2, 30};
  CHECK(valid(s) && !valid(bad));
}

static void editor() {
  SeasonEditor e{Seasons{}};
  e.change(-1);
  CHECK(e.value().snow_start.month == 10);
  CHECK(e.next());
  e.change(-1);
  CHECK(e.value().snow_start.day == 31);
  CHECK(e.next() && e.next() && !e.next());

  Seasons jan31;
  jan31.snow_start = {1, 31};
  SeasonEditor clamp{jan31};
  clamp.change(+1);
  CHECK(clamp.value().snow_start.month == 2 && clamp.value().snow_start.day == 28);
  SeasonEditor wrap{jan31};
  wrap.change(-1);
  CHECK(wrap.value().snow_start.month == 12);
}

static void overrides() {
  CHECK(overrideExpiry(local(2026, 12, 31, 20, 0)) == local(2027, 1, 1, 3, 0));
  CHECK(overrideExpiry(local(2027, 1, 1, 1, 0)) == local(2027, 1, 1, 3, 0));
  // Clocks jump from 2 to 3 AM on 2027-03-14.
  CHECK(overrideExpiry(local(2027, 3, 13, 20, 0)) == local(2027, 3, 14, 3, 0));
}

static void parsing(const std::string& sample) {
  Report r;
  CHECK(parseReport(sample.data(), sample.size(), r) == nullptr);
  CHECK(std::string(r.snow[0].name) == "Alta");
  CHECK(r.snow[0].depth_in == 58);
  CHECK(std::isnan(r.rivers[1].forecast_cfs[0]));  // Provo has no forecast
  const time_t before = r.generated_at;
  for (const std::string bad : {std::string("{"), std::string("{\"version\":2}"), std::string()}) {
    CHECK(parseReport(bad.data(), bad.size(), r) != nullptr);
    CHECK(r.generated_at == before);  // last good report survives
  }
  // An all-missing report must still draw without crashing.
  const std::string empty =
      R"({"version":1,"generated_at":1798000000,"snow":[{},{},{}],"rivers":[{},{},{}]})";
  CHECK(parseReport(empty.data(), empty.size(), r) == nullptr);
  CHECK(std::isnan(r.snow[0].depth_in));
  GFXcanvas1 canvas(kWidth, kHeight);
  drawReport(canvas, r, Mode::Snow, r.generated_at);
  drawReport(canvas, r, Mode::Fishing, r.generated_at);
}

int main(int argc, char** argv) {
  setenv("TZ", "MST7MDT,M3.2.0,M11.1.0", 1);
  tzset();
  std::ifstream in(argc > 1 ? argv[1] : "");
  const std::string sample((std::istreambuf_iterator<char>(in)), {});
  seasons();
  editor();
  overrides();
  parsing(sample);
  std::cout << (failures ? "FAILED\n" : "all firmware core tests passed\n");
  return failures ? 1 : 0;
}
