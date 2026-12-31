#pragma once
#include <stddef.h>

#include "model.h"

namespace core {

// Fills `out` from display.json. Returns nullptr on success or a short reason.
// `out` is only changed on success, so a bad download never destroys the last
// good report.
const char* parseReport(const char* json, size_t length, Report& out);

}  // namespace core
