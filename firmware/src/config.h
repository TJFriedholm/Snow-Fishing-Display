#pragma once

constexpr char kDataUrl[] = "https://tjfriedholm.github.io/Snow-Fishing-Display/display.json";
// US Mountain time, with its daylight saving rules.
constexpr char kTimeZone[] = "MST7MDT,M3.2.0,M11.1.0";

// The data changes hourly, but the GitHub job can start late, so look more
// often. The panel is only redrawn when the picture would differ.
constexpr unsigned long kPollMs = 15UL * 60 * 1000;
constexpr unsigned long kFirstRetryMs = 60UL * 1000;  // doubles up to kPollMs
constexpr unsigned long kSettingsTimeoutMs = 60UL * 1000;
constexpr unsigned long kHoldMs = 1000;
