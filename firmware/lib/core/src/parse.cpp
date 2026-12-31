#include "parse.h"

#include <ArduinoJson.h>
#include <string.h>

namespace core {
namespace {

// Copies into a fixed char array. The template parameter N is the array's real
// size, deduced by the compiler, so callers cannot pass the wrong length.
template <size_t N>
void copyText(char (&dest)[N], JsonVariantConst value) {
  const char* text = value.as<const char*>();
  strncpy(dest, text ? text : "", N - 1);
  dest[N - 1] = '\0';
}

float number(JsonVariantConst v) { return v.is<float>() ? v.as<float>() : NAN; }
time_t stamp(JsonVariantConst v) { return static_cast<time_t>(v.as<long long>()); }

Range range(JsonVariantConst v) {
  Range r;
  r.lo = number(v[0]);
  r.hi = number(v[1]);
  return r;
}

void readSnow(JsonObjectConst j, SnowSpot& s) {
  copyText(s.name, j["name"]);
  copyText(s.station, j["station"]);
  s.elevation_ft = j["elevation_ft"] | 0;  // "| 0" = default when missing
  s.depth_in = number(j["depth_in"]);
  s.depth_at = stamp(j["depth_at"]);
  s.depth_change_24h_in = number(j["depth_change_24h_in"]);
  copyText(s.second_station, j["second"]["station"]);
  s.second_elevation_ft = j["second"]["elevation_ft"] | 0;
  s.second_depth_in = number(j["second"]["depth_in"]);
  s.temp_f = number(j["temp_f"]);
  s.temp_at = stamp(j["temp_at"]);
  copyText(s.temp_station, j["temp_station"]);
  s.next24_in = range(j["next24_in"]);
  s.next72_in = range(j["next72_in"]);
  s.gust_mph = number(j["gust_mph"]);
  for (int i = 0; i < kSnowDays; i++) {
    copyText(s.days[i].label, j["days"][i]["label"]);
    s.days[i].snow = range(j["days"][i]["snow_in"]);
  }
}

void readRiver(JsonObjectConst j, RiverSpot& r) {
  copyText(r.name, j["name"]);
  copyText(r.place, j["place"]);
  r.flow_cfs = number(j["flow_cfs"]);
  r.flow_at = stamp(j["flow_at"]);
  r.flow_is_forecast = j["flow_is_forecast"] | false;
  r.change_24h_pct = number(j["change_24h_pct"]);
  r.change_7d_pct = number(j["change_7d_pct"]);
  r.median_cfs = number(j["median_cfs"]);
  r.release_changed = j["release_changed"] | false;
  copyText(r.second_place, j["second"]["place"]);
  r.second_flow_cfs = number(j["second"]["flow_cfs"]);
  r.water_temp_f = number(j["water_temp_f"]);
  copyText(r.water_temp_place, j["water_temp_place"]);
  r.air_hi_f = number(j["air_hi_f"]);
  r.air_lo_f = number(j["air_lo_f"]);
  for (int i = 0; i < kFlowPoints; i++) {
    r.past_cfs[i] = number(j["past_cfs"][i]);
    r.forecast_cfs[i] = number(j["forecast_cfs"][i]);
  }
}

}  // namespace

const char* parseReport(const char* json, size_t length, Report& out) {
  JsonDocument doc;
  if (deserializeJson(doc, json, length)) return "bad JSON";
  if ((doc["version"] | 0) != kSchemaVersion) return "wrong version";
  if (stamp(doc["generated_at"]) <= 0) return "no timestamp";
  if (doc["snow"].size() != kLocations || doc["rivers"].size() != kLocations)
    return "wrong location count";

  // static: a Report is a few KB, and this keeps it off the task's 8 KB stack.
  static Report fresh;
  fresh = Report();
  fresh.generated_at = stamp(doc["generated_at"]);
  for (int i = 0; i < kLocations; i++) {
    readSnow(doc["snow"][i], fresh.snow[i]);
    readRiver(doc["rivers"][i], fresh.rivers[i]);
  }
  out = fresh;
  return nullptr;
}

}  // namespace core
