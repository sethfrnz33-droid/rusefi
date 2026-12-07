#pragma once
// Native activity clock for the original TunerStudio/Lua interface. A request
// is recorded only by the accepted output-channel command (or the test fixture).
#include <cstdint>
int getSecondsSinceChannelsRequest();
uint32_t nativeTsRecordChannelsRequest();
