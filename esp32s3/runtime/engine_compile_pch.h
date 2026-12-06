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
#include "engine.h"
#include "map.h"
#include "engine_math.h"
#include "main_loop.h"
#include "perf_trace.h"
#include "tunerstudio_outputs.h"
#include "scheduler_lock.h"
#include "adc_inputs.h"
static_assert(sizeof(Engine)>0);
