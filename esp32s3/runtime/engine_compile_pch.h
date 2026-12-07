#include "pch.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <type_traits>
using thread_t=std::remove_pointer_t<TaskHandle_t>;
using iomode_t=uint32_t; // declaration-only probe, not mapped pin modes
struct ProbeIoPort;
using ioportid_t=ProbeIoPort*;
using ioportmask_t=uint32_t;

#include "cli_registry.h"
#include <rusefi/timer.h>
#define PUBLIC_API_WEAK __attribute__((weak))
#include "single_timer_executor.h"
#if defined(RUSEFI_ALL_MODULE_COMPILE_ONLY)
#include "all_module_platform_declarations.h"
#include "eficonsole.h"
#include "all_module_can_declarations.h"
#include "thread_priority.h"
#include "tps.h"
#include "exp_average.h"
#include "settings.h"
#include "common_headers.h"
#include <rusefi/fragments.h>
#include "maf.h"
#include "ego.h"
#include "thermistors.h"
// Original signature from hw_layer/ports/mpu_util.h; port headers not yet available.
bool mcuCanFlashWhileRunning();
#endif
#include "engine.h"
#include "map.h"
#include "engine_math.h"
#include "main_loop.h"
#include "perf_trace.h"
#include "tunerstudio_outputs.h"
#include "scheduler_lock.h"
#include "adc_inputs.h"
static_assert(sizeof(Engine)>0);
