#pragma once
#include "scheduler_lock.h"
inline bool isLocked() { return rusefi_esp32s3::locked(); }
