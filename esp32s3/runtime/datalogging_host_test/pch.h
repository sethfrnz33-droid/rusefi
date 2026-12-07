#pragma once
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cassert>
#define EFI_UNIT_TEST 1
#define EFI_PROD_CODE 0
#define efiAssertVoid(code,cond,msg) do { if (!(cond)) { assert(cond); return; } } while(0)
#define chvsnprintf std::vsnprintf
#define hasLotsOfRemainingStack() true // host fixture only: no native stack audit
