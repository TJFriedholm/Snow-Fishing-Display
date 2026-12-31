// The data the screen draws, filled in from display.json.
//
// Everything here is a fixed-size array or plain number, so a whole Report is
// one block of memory whose size is known at compile time. There is no
// new/delete and nothing to leak, which matters on a device that runs for
// months. NAN means "no value"; the layout draws it as "--".
#pragma once
#include <math.h>
#include <stdint.h>
#include <time.h>

namespace core {

constexpr int kSchemaVersion = 1;
constexpr int kLocations = 3;
constexpr int kSnowDays = 5;
constexpr int kFlowPoints = 7;  // each of: past days, forecast days

struct Range {
  float lo = NAN;
  float hi = NAN;
};

struct SnowDay {
  char label[4] = "";  // "Thu"
  Range snow;          // inches
};

struct SnowSpot {
  char name[16] = "";
  char station[20] = "";
  int elevation_ft = 0;
  float depth_in = NAN;
  time_t depth_at = 0;
  float depth_change_24h_in = NAN;
  char second_station[20] = "";
  int second_elevation_ft = 0;
  float second_depth_in = NAN;
  float temp_f = NAN;
  time_t temp_at = 0;
  char temp_station[20] = "";
  Range next24_in;
  Range next72_in;
  float gust_mph = NAN;
  SnowDay days[kSnowDays];
};

struct RiverSpot {
  char name[20] = "";
  char place[28] = "";
  float flow_cfs = NAN;
  time_t flow_at = 0;
  bool flow_is_forecast = false;
  float change_24h_pct = NAN;
  float change_7d_pct = NAN;
  float median_cfs = NAN;
  bool release_changed = false;
  char second_place[20] = "";
  float second_flow_cfs = NAN;
  float water_temp_f = NAN;
  char water_temp_place[20] = "";
  float air_hi_f = NAN;
  float air_lo_f = NAN;
  float past_cfs[kFlowPoints];      // daily means, oldest first
  float forecast_cfs[kFlowPoints];  // daily means, today first
  RiverSpot() {
    for (int i = 0; i < kFlowPoints; i++) past_cfs[i] = forecast_cfs[i] = NAN;
  }
};

struct Report {
  time_t generated_at = 0;
  SnowSpot snow[kLocations];
  RiverSpot rivers[kLocations];
};

}  // namespace core
