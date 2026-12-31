// reTerminal E1001 wiring. Panel pins match Seeed_GFX Setup520; buttons match
// the Zephyr reterminal_e1001 board definition. Checked against real hardware: NO.
#pragma once

constexpr int kEpdSck = 7;
constexpr int kEpdMosi = 9;
constexpr int kEpdCs = 10;
constexpr int kEpdDc = 11;
constexpr int kEpdReset = 12;
constexpr int kEpdBusy = 13;

// Pressed = LOW.
constexpr int kButtonRefresh = 3;
constexpr int kButtonLeft = 4;
constexpr int kButtonRight = 5;
