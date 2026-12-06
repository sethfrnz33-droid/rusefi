#pragma once
// Native ESP-IDF runtime foundation; no ChibiOS board headers or reduced tune.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <optional>
#include <rusefi/arrays.h>
#include <rusefi/efistringutil.h>
#include "rusefi_types.h"
#include "auto_generated_enums.h"
#include "auto_generated_commonenum.h"
#include "auto_generated_enginetypes.h"
#include "auto_generated_engine_type_e.h"
#include "error_handling.h"
#define US_TO_NT_MULTIPLIER 4
#include "efitime.h"
void efiPrintf(const char*, ...);
inline float absF(float x){return std::fabs(x);}
inline float convertKelvinToCelcius(float x){return x-273.15f;}
inline float convertCelsiusToKelvin(float x){return x+273.15f;}
#define INTERPOLATION_A(x1,y1,x2,y2) (((y1)-(y2))/((x1)-(x2)))
