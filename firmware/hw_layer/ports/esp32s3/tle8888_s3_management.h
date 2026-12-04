#pragma once
#include "tle8888_s3_protocol.h"
namespace tle8888_s3 {
constexpr uint16_t writeFrame(uint8_t reg,uint8_t value){return readFrame(reg)|1u|(uint16_t(value)<<8);}
constexpr uint8_t responses[16][4]={
    {0xff,0x0f,0xf0,0x00},{0xb0,0x40,0xbf,0x4f},{0xe9,0x19,0xe6,0x16},{0xa6,0x56,0xa9,0x59},
    {0x75,0x85,0x7a,0x8a},{0x3a,0xca,0x35,0xc5},{0x63,0x93,0x6c,0x9c},{0x2c,0xdc,0x23,0xd3},
    {0xd2,0x22,0xdd,0x2d},{0x9d,0x6d,0x92,0x62},{0xc4,0x34,0xcb,0x3b},{0x8b,0x7b,0x84,0x74},
    {0x58,0xa8,0x57,0xa7},{0x17,0xe7,0x18,0xe8},{0x4e,0xbe,0x41,0xb1},{0x01,0xf1,0x0e,0xfe}
};
constexpr uint16_t functionalResponse(uint8_t status){
    const unsigned count=(status>>4)&3u;
    return writeFrame(count?0x16:0x17,responses[status&15][3-count]);
}
struct WatchdogStatus {
    uint8_t window{},functional{},total{},diagnosis{};
    bool ready()const{return window<=32&&functional<=32&&total<=32;}
};
template<class Exchange> bool readRegister(Exchange& x,uint8_t reg,uint8_t& value){
    uint16_t rx=0;
    if(!x(readFrame(reg),rx)||!x(readFrame(reg),rx)||address(rx)!=reg)return false;
    value=data(rx);return true;
}
template<class Exchange> bool writeChecked(Exchange& x,uint8_t reg,uint8_t value){
    uint16_t rx=0;
    return x(writeFrame(reg,value),rx)&&x(readFrame(0x35),rx)&&address(rx)==reg;
}
// All management is deliberately inhibited. External INJEN/IGNEN must be held
// low independently. This does not configure the board's regulator or reset tree.
template<class Exchange,class Clock> class InhibitedManager {
public:
    bool initialize(Exchange& x,Clock& clock){
        initialized_=false;
        uint8_t v=0;
        if(!writeChecked(x,0x1c,1)||!readRegister(x,0x35,v)||(v&0x40))return false;
        if(!writeChecked(x,0x1e,1))return false;
        // Program direct-drive selection only; keep all enable and protection bits off/unchanged.
        for(unsigned i=0;i<4;i++){
            const uint8_t direct=(i==0||i==3)?0x0f:0;
            if(!writeChecked(x,0x57+i,direct)||!readRegister(x,0x57+i,v)||v!=direct)return false;
            if(!writeChecked(x,0x5b+i,0)||!readRegister(x,0x5b+i,v)||v!=0)return false;
        }
        // Start a known window phase. The datasheet states this config write
        // increments the WWD error counter; recovery is observed, not assumed.
        const auto before=clock();
        if(!writeChecked(x,0x5f,0xff))return false;
        const auto after=clock();
        if(after<before||after-before>300)return false;
        windowStart_=after;windowUncertainty_=after-before;
        nextFunctional_=after;initialized_=true;
        return true;
    }
    bool initialized()const{return initialized_;}
    uint64_t nextWindowUs()const{return windowStart_+106800;}
    bool service(Exchange& x,Clock& clock){
        if(!initialized_)return false;
        const auto now=clock();
        if(now<windowStart_)return fail(x);
        // Conservative intersection for +/-5% oscillator tolerance on the default
        // 100.8ms/12.8ms window. Include measured transaction/phase uncertainty.
        if(now-windowStart_>=106400){
            if(now-windowStart_+windowUncertainty_+300>107900)return fail(x);
            if(!writeChecked(x,0x15,3))return fail(x);
            const auto after=clock();
            if(after<now||after-now>300||after-windowStart_+windowUncertainty_>107900)return fail(x);
            windowStart_=after;windowUncertainty_=after-now;
        }
        if(now>=nextFunctional_){
            uint8_t question=0;
            if(!readRegister(x,0x38,question))return fail(x);
            const auto frame=functionalResponse(question);
            if(!writeChecked(x,address(frame),data(frame)))return fail(x);
            nextFunctional_=clock()+20000;
        }
        return true;
    }
    bool status(Exchange& x,WatchdogStatus& out){
        if(!initialized_)return false;
        WatchdogStatus s{};
        uint8_t op=0;
        if(!readRegister(x,0x36,s.window)||!readRegister(x,0x37,s.functional)||
           !readRegister(x,0x39,s.total)||!readRegister(x,0x2e,s.diagnosis)||
           !readRegister(x,0x35,op)||(op&0x40))return fail(x);
        s.window&=0x3f;s.functional&=0x3f;s.total&=0x3f;
        out=s;return true;
    }
private:
    bool initialized_=false;
    uint64_t windowStart_=0,windowUncertainty_=0,nextFunctional_=0;
    bool fail(Exchange& x){initialized_=false;writeChecked(x,0x1c,1);return false;}
};
}
