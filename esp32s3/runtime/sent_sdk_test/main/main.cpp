#include "native_sent_decoder.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
using rusefi::esp32s3::NativeSentDecoder;
static unsigned checks=0;
static void check(bool ok,const char* why){++checks;if(!ok){printf("SENT FAIL %s check=%u\n",why,checks);abort();}}
// Independent polynomial calculation: x^4+x^3+x^2+1.
static uint8_t step(uint8_t v){for(int i=0;i<4;++i)v=((v<<1)^((v&8)?13:0))&15;return v;}
static uint8_t crc(const uint8_t* n,unsigned mode){uint8_t c=5;for(unsigned i=mode?1:0;i<7;++i)c=mode?(step(c)^n[i]):step(c^n[i]);return mode==2?step(c):c;}
struct Generator {
    NativeSentDecoder decoder{20000};
    uint64_t t=0;
    uint16_t unit=240; // synthetic 80 MHz capture clock, nominal 3 us tick
    int edge(unsigned ticks,uint8_t flags=0){unsigned clocks=ticks*unit;t+=(clocks+79)/80;return decoder.pulse(clocks,flags,t);}
    int frame(unsigned mode,unsigned a,unsigned b,unsigned status,bool bad=false,bool pause=false){
        uint8_t n[]={uint8_t(status),uint8_t(a>>8),uint8_t((a>>4)&15),uint8_t(a&15),uint8_t(b&15),uint8_t((b>>4)&15),uint8_t(b>>8),0};
        n[7]=crc(n,mode);if(bad){unsigned v=0;while(v==crc(n,0)||v==crc(n,1)||v==crc(n,2))++v;n[7]=v;}
        if(pause)edge(96);
        edge(56);int r=0;for(auto x:n)r=edge(12+x);return r;
    }
    void expect(unsigned a,unsigned b,unsigned status){NativeSentDecoder::Reading v{};check(decoder.read(t,v),"read");check(v.signal0==a&&v.signal1==b&&v.status==status,"payload");}
    void train(unsigned mode,bool pause=false){for(unsigned i=0;i<6;++i)frame(mode,0xabc,0x123,0,false,pause);expect(0xabc,0x123,0);}
};
extern "C" void app_main(){
    unsigned accepted=0;
    for(unsigned mode=0;mode<3;++mode)for(bool pause:{false,true}){
        Generator g;NativeSentDecoder::Reading v{};check(!g.decoder.read(g.t,v),"blank invalid");g.train(mode,pause);
        for(unsigned i=0;i<256;++i){unsigned a=(i*17)&4095,b=4095-a;check(g.frame(mode,a,b,i&3,false,pause)==1,"frame valid");g.expect(a,b,i&3);++accepted;}
        check(g.frame(mode,123,456,0,true,pause)<0,"CRC rejection");g.expect((255*17)&4095,4095-((255*17)&4095),3);
        check(!g.decoder.read(g.t+20001,v),"stale rejected");
        check(g.edge(12,SENT_FLAG_HW_OVERFLOW)<0,"overflow");check(!g.decoder.read(g.t,v),"overflow invalidates");g.train(mode,pause);
        check(g.decoder.pulse(100,0,g.t)<0,"nonmonotonic");check(!g.decoder.read(g.t,v),"nonmonotonic invalidates");g.train(mode,pause);
        g.t+=20001;check(g.edge(56)==0,"gap recalibration");check(!g.decoder.read(g.t,v),"gap invalidates");g.train(mode,pause);
        g.decoder.reset();check(!g.decoder.read(g.t,v),"reset invalidates");
    }
    printf("NATIVE SENT PASS | frames=%u checks=%u three CRC variants, pause, overflow, stale, resync\n",accepted,checks);fflush(stdout);
}
