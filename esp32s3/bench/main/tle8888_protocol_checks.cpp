#include "tle8888_s3_protocol.h"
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
