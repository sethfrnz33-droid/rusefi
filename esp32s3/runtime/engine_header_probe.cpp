// Declaration-only compile probe. No GPIO or thread compatibility implementation.
#include "pch.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <type_traits>
using thread_t=std::remove_pointer_t<TaskHandle_t>;
using iomode_t=uint32_t;
struct ProbeIoPort;
using ioportid_t=ProbeIoPort*;
using ioportmask_t=uint32_t;
float clampF(float min,float value,float max);
#include "cli_registry.h"
#include <rusefi/timer.h>
#include "engine.h"
static_assert(sizeof(Engine)>0);
