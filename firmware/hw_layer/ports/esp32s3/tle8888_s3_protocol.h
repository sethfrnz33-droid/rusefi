#pragma once
#include <cstdint>
#include <cstddef>
namespace tle8888_s3 {
// Matches the existing rusEFI driver's frame macros and response extraction.
constexpr uint16_t readFrame(uint8_t reg){return uint16_t(reg&0x7f)<<1;}
constexpr uint8_t address(uint16_t frame){return uint8_t((frame>>1)&0x7f);}
constexpr uint8_t data(uint16_t frame){return uint8_t(frame>>8);}
struct Diagnostics {
    uint8_t out[5]{},ppov{},bridge[2]{},ign{},op[2]{},watchdog{};
};
// Pipelined reads: the response belongs to the preceding frame on the SAME chip.
// No writes, watchdog servicing, or output enables in this diagnostic layer.
// The exchange provider must be single-owner for the duration of a snapshot.
template<class Exchange> bool readDiagnostics(Exchange&& exchange,Diagnostics& output){
    constexpr uint8_t regs[]={0x25,0x26,0x27,0x28,0x29,0x2a,0x2b,0x2c,0x2d,0x34,0x35,0x2e,0x34};
    uint8_t values[12]{};
    uint16_t rx=0;
    for(size_t i=0;i<sizeof(regs);i++){
        if(!exchange(readFrame(regs[i]),rx))return false;
        if(i){if(address(rx)!=regs[i-1])return false;values[i-1]=data(rx);}
    }
    Diagnostics next{};
    for(unsigned i=0;i<5;i++)next.out[i]=values[i];
    next.ppov=values[5];next.bridge[0]=values[6];next.bridge[1]=values[7];next.ign=values[8];
    next.op[0]=values[9];next.op[1]=values[10];next.watchdog=values[11];
    output=next;return true;
}
}
