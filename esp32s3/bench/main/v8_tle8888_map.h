#pragma once
#include <cstdint>
// Logical mapping only, not PCB GPIO numbers or an electrical driver.
// TLE8888 datasheet IN1..4 = OUT1..4, IN5..8 = IGN1..4.
struct V8DirectChannel { uint8_t chip,input; };
constexpr V8DirectChannel v8DirectChannel(unsigned cylinderZeroBased,bool ignition){
    return {uint8_t(cylinderZeroBased/4),uint8_t(1+cylinderZeroBased%4+(ignition?4:0))};
}
