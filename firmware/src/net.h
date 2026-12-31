#pragma once
#include "model.h"

namespace net {

void begin();         // starts Wi-Fi (reconnects by itself) and network time
bool clockIsSet();    // false until the first time sync after power-on

// Downloads and parses the report. Returns nullptr on success, or a short
// reason, in which case `report` is left as it was.
const char* fetch(core::Report& report);

}  // namespace net
