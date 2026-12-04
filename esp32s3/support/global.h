#pragma once
// Standalone scheduler validation only. Not a replacement for production global.h.
#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <utility>
#include <iterator>
#include <algorithm>
#include <rusefi/rusefi_time_types.h>
using efidur_t = efitick_t;
using efitimems_t = uint32_t;
#define EFI_PROD_CODE 0
#define EFI_UNIT_TEST 0
#define EFI_SIMULATOR 0
#define EFI_SIGNAL_EXECUTOR_ONE_TIMER 1
#define EFI_ENABLE_ASSERTS 1
#define EFI_TUNER_STUDIO 0
#define EFI_DETAILED_LOGGING 0
#define US_TO_NT_MULTIPLIER 4
#define US2NT(x) (static_cast<efitick_t>(x) * US_TO_NT_MULTIPLIER)
#define NT2US(x) ((x) / US_TO_NT_MULTIPLIER)
#define UNUSED(x) ((void)(x))
#define UNIT_TEST_BUSY_WAIT_CALLBACK() do {} while (0)
namespace efi { using std::size; }
uint32_t getTimeNowLowerNt();
efitick_t getTimeNowNt();
