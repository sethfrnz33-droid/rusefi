#pragma once
// Probe-only minimal global header; the actual controller and timer code is compiled.
#include "native_virtual_timer.h"
using systime_t = TickType_t;
#define TIME_MS2I(ms) pdMS_TO_TICKS(ms)
