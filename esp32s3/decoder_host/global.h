#pragma once
#include <rusefi/rusefi_time_types.h>
#define US_TO_NT_MULTIPLIER 4
#define US2NT(x) (static_cast<efitick_t>(x)*US_TO_NT_MULTIPLIER)
#define EFI_UNIT_TEST 0
