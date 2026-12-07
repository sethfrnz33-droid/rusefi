#include "isotp.h"
#include "esp_log.h"
#include <cstdlib>
// Test-only virtual transport. No real engine, hardware or command processing.
static CanListener* listener = nullptr;
static unsigned fc = 0;
void registerCanListener(CanListener& l) { if(listener) std::abort(); listener=&l; }
void unregisterCanListener(CanListener& l) { if(listener!=&l) std::abort(); listener=nullptr; }
CanTxMessage::CanTxMessage(CanCategory c,uint32_t id,uint8_t dlc,size_t bus,bool ext):category(c),busIndex(bus) { m_frame={};m_frame.DLC=dlc;m_frame.IDE=ext;if(ext)m_frame.EID=id;else m_frame.SID=id; }
CanTxMessage::~CanTxMessage() { if(m_frame.DLC!=8 || m_frame.data8[0]!=0x30 || m_frame.data8[1]!=0 || m_frame.data8[2]!=0) std::abort(); ++fc; }
uint8_t& CanTxMessage::operator[](size_t n) { if(n>=8) std::abort(); return m_frame.data8[n]; }
static unsigned checks=0;
static void check(bool b){++checks;if(!b){ESP_LOGE("isotp","check %u failed",checks);std::abort();}}
static void inject(IsoTpRx& rx,std::initializer_list<uint8_t> data,int dlc=-1){CANRxFrame f{};f.DLC=dlc<0?data.size():dlc;size_t i=0;for(auto v:data){if(i>=8)std::abort();f.data8[i++]=v;}rx.decodeFrame(f,0);}
extern "C" void app_main(){
 IsoTpRx rx(0,0x700,0x701); check(listener==&rx);
 uint8_t b[20];size_t n;
 auto read=[&](int expected,size_t bytes,size_t cap=16){memset(b,0xa5,sizeof b);n=cap;check(rx.readTimeout(b,&n,0)==expected);check(n==bytes);for(size_t i=cap;i<sizeof b;++i)check(b[i]==0xa5);};
 for(unsigned i=0;i<128;i++){
  inject(rx,{0x03,1,2,3});read(0,3);check(b[0]==1&&b[1]==2&&b[2]==3);
  inject(rx,{0x30,0,0});inject(rx,{0x01,0x42});read(0,1);check(b[0]==0x42);
  inject(rx,{0x10,0x0a,0,1,2,3,4,5});inject(rx,{0x21,6,7,8,9});read(0,10);for(unsigned k=0;k<10;k++)check(b[k]==k);
  inject(rx,{0x10,0x0a,0,1,2,3,4,5});inject(rx,{0x21,6,7,8,9});read(1,4,4);for(unsigned k=0;k<4;k++)check(b[k]==k);
  inject(rx,{0x0f,1});read(-3,0);
  inject(rx,{0x10,0x0a});read(-3,0);
  inject(rx,{0x10,0x07,1,2,3,4,5,6});read(-3,0);
  inject(rx,{0x21,1});read(-2,0);
  inject(rx,{0x10,0x0a,0,1,2,3,4,5});inject(rx,{0x22,6,7,8,9});read(-2,6);
  inject(rx,{0x10,0x0a,0,1,2,3,4,5});inject(rx,{0x01,6});read(-3,6);
  inject(rx,{0x10,0x0a,0,1,2,3,4,5});read(-1,6);
  inject(rx,{0x01,0x77});read(0,1);check(b[0]==0x77);
  inject(rx,{0x01,0x77},15);read(-3,0);
  inject(rx,{0x30,0});read(-3,0);
  inject(rx,{0x01,0x55});n=0;check(rx.readTimeout(nullptr,&n,0)==0&&n==0);
  if((i&15)==0)vTaskDelay(1);
 }
 check(fc==128*5);ESP_LOGI("isotp","ISOTP RX PASS | assertions=%u | flow_control=%u | no physical CAN",checks,fc);
}
