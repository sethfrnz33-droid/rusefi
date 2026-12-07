#include "dual_tle8888_board_pins.h"
#include <cassert>
#include <cstdio>
int main() {
    using namespace rusefi_esp32s3::dual_tle8888_board;
    assert(valid());
    uint32_t used=0;
    for (unsigned i=0;i<8;++i) for(bool ign:{false,true}) {
        int p=cylinderPin(i,ign);
        assert(p>=0 && p<32 && !(used&(uint32_t{1}<<p)));
        used|=uint32_t{1}<<p;
    }
    assert(__builtin_popcount(used)==16);
    assert(!available(0)&&!available(3)&&!available(19)&&!available(20));
    for(int i=22;i<=37;++i)assert(!available(i));
    assert(!available(45)&&!available(46));
    std::printf("PASS: %zu distinct usable GPIOs, 16 direct channels, reserved pins excluded\n",assigned.size());
}
