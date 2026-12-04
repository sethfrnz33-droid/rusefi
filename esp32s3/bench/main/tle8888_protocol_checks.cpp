#include "tle8888_s3_protocol.h"
#include "tle8888_s3_management.h"
#include <cstdlib>
#include <cstdio>
namespace {
using namespace tle8888_s3;
struct Fake {
    uint8_t seed,prev=0x34;
    unsigned calls=0,failAt=0,corruptAt=0;
    bool transfer(uint16_t tx,uint16_t& rx){
        ++calls;
        if(tx&1u)std::abort();
        if(calls==failAt)return false;
        rx=uint16_t(readFrame(prev)|(uint16_t(uint8_t(seed+prev))<<8));
        if(calls==corruptAt)rx^=2;
        prev=address(tx);return true;
    }
};
}
unsigned runTle8888ProtocolChecks(){
    unsigned count=0;
    auto check=[&](bool ok){++count;if(!ok)std::abort();};
    for(unsigned i=0;i<128;i++){
        check(address(readFrame(i))==i);
        check((readFrame(i)&1)==0);
    }
    Fake a{0x10},b{0x70};
    Diagnostics x{},y{};
    auto read=[&](Fake& f,Diagnostics& out){return readDiagnostics([&](uint16_t tx,uint16_t& rx){return f.transfer(tx,rx);},out);};
    for(unsigned i=0;i<100;i++){
        check(read(a,x));check(read(b,y));
        for(unsigned j=0;j<5;j++){check(x.out[j]==0x35+j);check(y.out[j]==0x95+j);}
        check(x.ign==0x3d&&y.ign==0x9d);
        check(x.watchdog==0x3e&&y.watchdog==0x9e);
        check(x.op[0]==0x44&&y.op[0]==0xa4);
    }
    for(unsigned i=1;i<=13;i++){
        Fake f{0x10};f.failAt=i;Diagnostics untouched{};untouched.ign=0xee;
        check(!read(f,untouched));check(untouched.ign==0xee);
    }
    for(unsigned i=2;i<=13;i++){
        Fake f{0x10};f.corruptAt=i;Diagnostics untouched{};untouched.ign=0xee;
        check(!read(f,untouched));check(untouched.ign==0xee);
    }
    return count;
}

namespace {
struct SimClock {uint64_t now=0;uint64_t operator()(){return now;}};
struct ManagementFake {
    SimClock& clock;
    uint8_t regs[128]{},prev=0x34;
    unsigned functionalWrites=0,windowWrites=0;
    bool failNext=false;
    bool operator()(uint16_t tx,uint16_t& rx){
        clock.now+=20;
        if(failNext){failNext=false;return false;}
        rx=uint16_t(readFrame(prev)|(uint16_t(regs[prev])<<8));
        prev=address(tx);
        if(tx&1){
            const auto v=data(tx);
            if(prev==0x1c){if(v!=1)std::abort();regs[0x35]&=~0x40;}
            else if(prev==0x15){if(v!=3)std::abort();++windowWrites;}
            else if(prev==0x16||prev==0x17){
                if(tx!=functionalResponse(regs[0x38]))std::abort();
                ++functionalWrites;
                const auto c=(regs[0x38]>>4)&3;
                regs[0x38]=uint8_t((regs[0x38]&15)|((c?c-1:3)<<4));
            }else regs[prev]=v;
        }
        return true;
    }
};
}
unsigned runTle8888ManagementChecks(){
    unsigned count=0;
    auto check=[&](bool ok){++count;if(!ok)std::abort();};
    SimClock clockA,clockB;
    ManagementFake a{clockA},b{clockB};
    a.regs[0x35]=b.regs[0x35]=0x40;
    a.regs[0x38]=0x30;b.regs[0x38]=0x3f;
    InhibitedManager<ManagementFake,SimClock> ma,mb;
    check(ma.initialize(a,clockA));check(mb.initialize(b,clockB));
    check(a.regs[0x35]==0&&b.regs[0x35]==0);
    for(unsigned i=0;i<4;i++){
        check(a.regs[0x57+i]==((i==0||i==3)?15:0));
        check(b.regs[0x5b+i]==0);
    }
    for(unsigned i=0;i<16;i++)for(unsigned c=0;c<4;c++){
        const auto frame=functionalResponse(uint8_t(i|(c<<4)));
        check(address(frame)==(c?0x16:0x17));check(data(frame)==responses[i][3-c]);
    }
    for(unsigned i=0;i<12;i++){
        clockA.now+=20000;
        if(clockA.now>=ma.nextWindowUs())clockA.now=ma.nextWindowUs();
        check(ma.service(a,clockA));
        if(i%3==0){clockB.now=mb.nextWindowUs();check(mb.service(b,clockB));}
    }
    check(a.windowWrites>0&&b.windowWrites>0);
    check(a.functionalWrites>0&&b.functionalWrites>0);
    WatchdogStatus st{};
    a.regs[0x36]=33;check(ma.status(a,st)&&!st.ready());
    a.regs[0x36]=0;check(ma.status(a,st)&&st.ready());
    b.failNext=true;clockB.now=mb.nextWindowUs();check(!mb.service(b,clockB));check(!mb.initialized());
    check(ma.initialized());
    clockA.now=ma.nextWindowUs()+3000;check(!ma.service(a,clockA));check(!ma.initialized());
    return count;
}
