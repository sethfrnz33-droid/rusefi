#include "global.h"
#include "can_msg_tx.h"
#include "esp_log.h"
#include <inttypes.h>
struct CANDriver { unsigned bus; };
static CANDriver devices[2]={{0},{1}};
static FixtureEngine e;
static FixtureConfig c;
FixtureEngine* engine=&e;
FixtureConfig* engineConfiguration=&c;
static unsigned checks=0;
static void check(bool v){++checks;if(!v){ESP_LOGE("can-tx","check %u failed",checks);std::abort();}}
struct Received { unsigned bus; CANTxFrame frame; };
static Received received[4096];
static std::atomic<unsigned> count{0};
static std::atomic<bool> busy{false};
static std::atomic<unsigned> attempts{0};
msg_t canTransmit(CANDriver* dev,canmbx_t,CANTxFrame* frame,can_sysinterval_t timeout){
    if(timeout || !dev || dev->bus>1 || frame->DLC>8 || frame->RTR)std::abort();
    ++attempts;
    if(busy.load())return MSG_TIMEOUT;
    auto i=count.load();if(i>=4096)std::abort();received[i]={dev->bus,*frame};count.store(i+1,std::memory_order_release);return MSG_OK;
}
static bool enqueue(unsigned bus,unsigned data){CanTxMessage m(CanCategory::SERIAL,0x321,2,bus,false);m[0]=uint8_t(data);m[1]=uint8_t(data>>8);return m.submit();}
static void assertFrame(unsigned i,unsigned bus,unsigned data){check(i<count.load());auto& f=received[i];check(f.bus==bus && CAN_ID(f.frame)==0x321 && f.frame.DLC==2);check(f.frame.data8[0]==(data&255)&&f.frame.data8[1]==(data>>8));}
struct SendJob { unsigned bus,data; TickType_t timeout; std::atomic<bool> started{false}; std::atomic<bool> done{false}; msg_t result=999; };
static void sender(void* p){auto& j=*static_cast<SendJob*>(p);CanTxMessage m(CanCategory::SERIAL,0x321,2,j.bus,false);m.setShortValue(j.data,0);j.started=true;j.result=m.submitAndWait(j.timeout);j.done=true;vTaskDelete(nullptr);}
static void launch(SendJob& j){check(xTaskCreatePinnedToCore(sender,"tx_sender",4096,&j,8,nullptr,1)==pdPASS);while(!j.started.load())vTaskDelay(1);vTaskDelay(2);}
static void finish(SendJob& j,msg_t result){auto t=xTaskGetTickCount();while(!j.done.load()){if(xTaskGetTickCount()-t>100)std::abort();vTaskDelay(1);}check(j.result==result);vTaskDelay(1);}
extern "C" void app_main(){
    CanTxMessage::setDevice(0,&devices[0]);CanTxMessage::setDevice(1,&devices[1]);
    for(unsigned round=0;round<32;++round){
        auto base=count.load();auto drops=CanTxMessage::getQueueDropCount(0);
        for(unsigned i=0;i<32;++i)check(enqueue(0,round*32+i));
        check(!enqueue(0,0));check(CanTxMessage::getQueueDropCount(0)==drops+1);
        for(unsigned i=0;i<8;++i)check(enqueue(1,round*8+i));
        CanTxMessage::service(0);CanTxMessage::service(1);
        check(count.load()==base+40);
        for(unsigned i=0;i<32;++i)assertFrame(base+i,0,round*32+i);
        for(unsigned i=0;i<8;++i)assertFrame(base+32+i,1,round*8+i);
        vTaskDelay(1);
    }
    auto base=count.load();busy=true;check(enqueue(0,1));check(!CanTxMessage::serviceOne(0));check(count.load()==base);
    busy=false;check(CanTxMessage::serviceOne(0));assertFrame(base,0,1);
    base=count.load();busy=true;check(enqueue(0,2));check(!CanTxMessage::serviceOne(0));vTaskDelay(12);check(CanTxMessage::serviceOne(0));check(count.load()==base);busy=false;
    CanTxMessage::removeDevice(0);check(!enqueue(0,3));CanTxMessage::setDevice(0,&devices[0]);
    e.allowCanTx=false;check(!enqueue(0,3));e.allowCanTx=true;
    for(unsigned r=0;r<16;++r){
        base=count.load();SendJob a{0,r,100},b{0,100+r,100};launch(a);launch(b);
        CanTxMessage::service(0);finish(a,MSG_OK);finish(b,MSG_OK);assertFrame(base,0,r);assertFrame(base+1,0,100+r);
        base=count.load();SendJob timed{0,200+r,5};launch(timed);finish(timed,MSG_TIMEOUT);check(CanTxMessage::serviceOne(0));check(count.load()==base);
        SendJob reset{1,300+r,100};launch(reset);CanTxMessage::removeDevice(1);finish(reset,MSG_RESET);check(!CanTxMessage::serviceOne(1));CanTxMessage::setDevice(1,&devices[1]);
    }
    // Producer must wait when both completion slots are occupied.
    base=count.load();SendJob a{0,500,100},b{0,501,100},d{0,502,100};launch(a);launch(b);launch(d);
    CanTxMessage::service(0);finish(a,MSG_OK);finish(b,MSG_OK);vTaskDelay(2);CanTxMessage::service(0);finish(d,MSG_OK);assertFrame(base,0,500);assertFrame(base+1,0,501);assertFrame(base+2,0,502);
    ESP_LOGI("can-tx","CAN TX PROBE PASS | checks=%u | accepted=%u | attempts=%u | virtual transport only",checks,count.load(),attempts.load());
}
