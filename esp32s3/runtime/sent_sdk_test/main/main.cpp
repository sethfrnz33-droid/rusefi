#include "native_sent_decoder.h"
#include "native_sent_capture.h"
#include "native_sent_queue.h"
#include "native_sent_irq.h"
#include "native_sent_snapshot.h"
#include "driver/gptimer.h"
#include "esp_timer.h"
#include <atomic>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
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
using rusefi::esp32s3::NativeSentCapture;
using CaptureResult=NativeSentCapture::Result;
struct CaptureGenerator {
    NativeSentCapture capture{20000,80000000};
    uint32_t counter=UINT32_MAX-1000, sequence=UINT32_MAX-3;
    uint64_t timeUs=1000;
    CaptureResult pulse(unsigned ticks,uint8_t flags=0,unsigned skipped=0){
        counter+=ticks*240; sequence+=1+skipped; timeUs+=ticks*3;
        return capture.edge({counter,sequence,timeUs,flags});
    }
    CaptureResult frame(unsigned mode,unsigned a,unsigned b){
        uint8_t n[]={0,uint8_t(a>>8),uint8_t((a>>4)&15),uint8_t(a&15),uint8_t(b&15),uint8_t((b>>4)&15),uint8_t(b>>8),0};
        n[7]=crc(n,mode); pulse(56);CaptureResult r=CaptureResult::NoFrame;
        for(auto x:n)r=pulse(12+x);
        return r;
    }
    void train(unsigned mode){for(unsigned i=0;i<8;++i)frame(mode,0xabc,0x123);expect(0xabc,0x123);}
    void expect(unsigned a,unsigned b){NativeSentDecoder::Reading v{};check(capture.read(timeUs,v),"capture read");check(v.signal0==a&&v.signal1==b,"capture payload");}
    void invalid(){NativeSentDecoder::Reading v{};check(!capture.read(timeUs,v),"capture invalidated");}
};
static void testCapture(){
    unsigned frames=0;
    CaptureGenerator a,b;
    check(a.capture.edge({a.counter,a.sequence,a.timeUs,0})==CaptureResult::Primed,"first edge only primes");
    a.train(0); b.train(2);
    check(a.counter<1000000 && a.sequence<100,"counter and sequence wrap");
    for(unsigned i=0;i<256;++i){
        unsigned x=(i*17)&4095,y=(i*29)&4095;
        check(a.frame(0,x,4095-x)==CaptureResult::Frame,"capture A");
        check(b.frame(2,y,4095-y)==CaptureResult::Frame,"capture B");
        a.expect(x,4095-x);b.expect(y,4095-y);frames+=2;
    }
    check(a.pulse(12,0,1)==CaptureResult::Fault,"missing sequence");a.invalid();
    b.expect((255*29)&4095,4095-((255*29)&4095));a.train(0);
    check(a.pulse(12,SENT_FLAG_HW_OVERFLOW)==CaptureResult::Fault,"capture overflow");a.invalid();a.train(0);
    check(a.capture.edge({a.counter,a.sequence+1,a.timeUs+1,0})==CaptureResult::Fault,"zero interval");a.invalid();
    a.capture.reset();a.train(0);
    check(a.pulse(300)==CaptureResult::Fault,"interval exceeds decoder width");a.invalid();a.train(0);
    a.timeUs+=20001;check(a.pulse(56)==CaptureResult::Fault,"long gap");a.invalid();a.train(0);
    check(a.capture.edge({a.counter+240,a.sequence+1,a.timeUs,0})==CaptureResult::Fault,"nonmonotonic acquisition time");a.invalid();
    a.capture.reset();a.train(0);
    NativeSentDecoder::Reading v{};check(!a.capture.read(a.timeUs+20001,v),"capture stale");
    a.capture.reset();a.invalid();
    NativeSentCapture bad(60000000,80000000);check(bad.edge({0,0,1,0})==CaptureResult::Fault,"ambiguous wrap configuration");
    NativeSentCapture zero(20000,0);check(zero.edge({0,0,1,0})==CaptureResult::Fault,"zero clock");
    printf("NATIVE SENT CAPTURE PASS | frames=%u counter/sequence wrap, loss, invalidation, independent channels\n",frames);
}
using rusefi::esp32s3::NativeSentQueue;
using Queue = NativeSentQueue<32>;
struct QueueGenerator {
    Queue queue{20000,80000000};
    uint32_t counter=UINT32_MAX-1000, sequence=UINT32_MAX-3;
    uint64_t t=1000;
    bool pulse(unsigned ticks, uint8_t flags=0) {
        counter+=ticks*240; ++sequence; t+=ticks*3;
        return queue.post({counter,sequence,t,flags});
    }
    bool frame(unsigned a,unsigned b) {
        uint8_t n[]={0,uint8_t(a>>8),uint8_t((a>>4)&15),uint8_t(a&15),uint8_t(b&15),uint8_t((b>>4)&15),uint8_t(b>>8),0};
        n[7]=crc(n,2);
        if(!pulse(56))return false;
        for(auto x:n)if(!pulse(12+x))return false;
        return true;
    }
    unsigned drain() {
        unsigned frames=0;
        for(unsigned i=0;i<33;++i){auto r=queue.serviceOne();if(r==Queue::Result::Idle)return frames;if(r==Queue::Result::Frame)++frames;}
        check(false,"bounded queue drain");return 0;
    }
    void train(){for(unsigned i=0;i<8;++i){check(frame(0xabc,0x123),"queue training post");drain();}expect(0xabc,0x123);}
    void expect(unsigned a,unsigned b){NativeSentDecoder::Reading v{};check(queue.read(t,v),"queue reading");check(v.signal0==a&&v.signal1==b,"queue payload");}
    void invalid(){NativeSentDecoder::Reading v{7,42,43,1234};check(!queue.read(t,v),"queue invalid");check(v.status==7&&v.signal0==42&&v.signal1==43&&v.capturedUs==1234,"no output modification");}
};
static QueueGenerator crossCore;
static TaskHandle_t consumerTask, producerTask;
static constexpr unsigned crossFrames=512;
static void queueProducer(void*) {
    for(unsigned i=0;i<crossFrames;++i){
        const unsigned value=(i*31)&4095;
        if(!crossCore.frame(value,4095-value))abort();
        xTaskNotifyGive(consumerTask);
        if(ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000))!=1)abort();
    }
    vTaskDelete(nullptr);
}
static void testQueue(){
    static QueueGenerator a,b; // test buffers do not belong on app_main stack
    a.train(); b.train();
    for(unsigned i=0;i<32;++i)check(a.pulse(12),"fill queue");
    check(!a.pulse(12),"queue full rejects");
    check(!a.pulse(12),"latched queue rejects");
    check(a.queue.pending(),"fault pending without future edge");
    a.invalid(); // read itself must service the loss, even with no later edge
    check(!a.queue.pending(),"backlog discarded");
    check(a.queue.serviceOne()==Queue::Result::Idle,"no replay after fault");
    b.expect(0xabc,0x123);a.train();
    a.queue.reportLoss(); // capture producer reports hardware loss without an edge
    check(a.queue.pending(),"standalone hardware loss pending");a.invalid();a.train();
    check(!a.pulse(12,SENT_FLAG_HW_OVERFLOW),"flagged capture rejected");
    check(a.queue.serviceOne()==Queue::Result::Fault,"consumer notified");a.invalid();a.train();
    check(a.frame(0x456,0x789),"queued complete frame");a.invalid();
    check(a.drain()==1,"complete frame consumed");a.expect(0x456,0x789);
    check(!a.queue.pending(),"queue empty");
    crossCore.train();
    consumerTask=xTaskGetCurrentTaskHandle();
    check(xTaskCreatePinnedToCore(queueProducer,"sent_producer",4096,nullptr,5,&producerTask,1-xPortGetCoreID())==pdPASS,"cross core producer");
    for(unsigned i=0;i<crossFrames;++i){
        check(ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000))==1,"producer frame ready");
        check(crossCore.drain()==1,"cross core frame");
        const unsigned value=(i*31)&4095;crossCore.expect(value,4095-value);
        xTaskNotifyGive(producerTask);
    }
    printf("NATIVE SENT QUEUE PASS | frames=%u full queue, silent loss, isolated channels, cross-core delivery\n",crossFrames);
}
using Irq = rusefi::esp32s3::NativeSentIrq<64>;
namespace {
constexpr unsigned irqFrames=72, irqEdges=irqFrames*9;
struct IrqFixture {
    Irq* irq;
    uint32_t deadlines[irqEdges+1]{};
    unsigned index=0; // sole ISR writer; read after stopped timer
    std::atomic<bool> failed{false};
    std::atomic<bool> lossSent{false};
};
static bool timerCapture(gptimer_handle_t timer,const gptimer_alarm_event_data_t* event,void* arg){
    auto& f=*static_cast<IrqFixture*>(arg);
    const unsigned i=f.index++;
    if(i>irqEdges || event->alarm_value!=f.deadlines[i]) {
        f.failed.store(true,std::memory_order_release);
        return f.irq->lossFromIsr();
    }
    if(i==irqEdges){
        f.lossSent.store(true,std::memory_order_release);
        return f.irq->lossFromIsr();
    }
    gptimer_alarm_config_t next{};next.alarm_count=f.deadlines[i+1];
    if(gptimer_set_alarm_action(timer,&next)!=ESP_OK){
        f.failed.store(true,std::memory_order_release);
        return f.irq->lossFromIsr();
    }
    // Synthetic edge counter from programmed alarm, not a physical pin.
    // Timestamp is observed in the actual SDK interrupt callback.
    return f.irq->postFromIsr({uint32_t(event->alarm_value),i,uint64_t(esp_timer_get_time()),0});
}
static void testIrq(){
    // Dedicated app_main task owns the notification slot; prior test drained it.
    static Irq irq{20000,4000000,xTaskGetCurrentTaskHandle()};
    static IrqFixture f{&irq};
    uint8_t n[]={0,0xa,0xb,0xc,3,2,1,0};n[7]=crc(n,2);
    uint32_t deadline=80000; unsigned k=0;
    for(unsigned j=0;j<irqFrames;++j){deadline+=56*12;f.deadlines[k++]=deadline;for(auto x:n){deadline+=(12+x)*12;f.deadlines[k++]=deadline;}}
    f.deadlines[k]=deadline+8000; // one silent loss interrupt after final edge
    gptimer_handle_t timer=nullptr;gptimer_config_t config{};
    config.clk_src=GPTIMER_CLK_SRC_DEFAULT;config.direction=GPTIMER_COUNT_UP;config.resolution_hz=4000000;config.intr_priority=3;
    ESP_ERROR_CHECK(gptimer_new_timer(&config,&timer));
    uint32_t hz=0;ESP_ERROR_CHECK(gptimer_get_resolution(timer,&hz));check(hz==4000000,"IRQ clock");
    gptimer_event_callbacks_t cb{};cb.on_alarm=timerCapture;
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(timer,&cb,&f));
    ESP_ERROR_CHECK(gptimer_enable(timer));ESP_ERROR_CHECK(gptimer_set_raw_count(timer,0));
    gptimer_alarm_config_t first{};first.alarm_count=f.deadlines[0];
    ESP_ERROR_CHECK(gptimer_set_alarm_action(timer,&first));ESP_ERROR_CHECK(gptimer_start(timer));
    unsigned frames=0, reads=0;bool loss=false;
    const auto end=esp_timer_get_time()+1000000;
    while(!loss && esp_timer_get_time()<end){
        (void)irq.wait(1);
        for(;;){
            const auto r=irq.serviceOne();
            if(r==Irq::Result::Idle)break;
            if(r==Irq::Result::Fault){
                if(f.lossSent.load(std::memory_order_acquire)){loss=true;break;}
                check(!f.failed.load(std::memory_order_acquire),"timer source error");
            }
            if(r==Irq::Result::Frame)++frames;
        }
        NativeSentDecoder::Reading v{};
        if(irq.read(esp_timer_get_time(),v)){
            check(v.signal0==0xabc&&v.signal1==0x123&&v.status==0,"IRQ payload");++reads;
        }
    }
    ESP_ERROR_CHECK(gptimer_stop(timer));ESP_ERROR_CHECK(gptimer_disable(timer));ESP_ERROR_CHECK(gptimer_del_timer(timer));
    check(loss&&!f.failed.load()&&f.index==irqEdges+1,"silent IRQ loss delivered");
    check(frames>=irqFrames-6&&reads>0,"IRQ frames decoded");
    NativeSentDecoder::Reading v{};check(!irq.read(esp_timer_get_time(),v),"IRQ silent loss invalidates");
    // An old notification must not cause the finite wait to return early.
    xTaskNotifyGive(xTaskGetCurrentTaskHandle());
    const TickType_t before=xTaskGetTickCount();
    check(!irq.wait(3),"IRQ idle timeout with stale notification");
    check(TickType_t(xTaskGetTickCount()-before)>=3,"IRQ actual timeout elapsed");
    printf("NATIVE SENT IRQ PASS | edges=%u decoded=%u reads=%u silent loss wake and idle timeout\n",irqEdges,frames,reads);
}
}
using Snapshot = rusefi::esp32s3::NativeSentSnapshot;
namespace {
static Snapshot snapshot{20000};
static TaskHandle_t snapshotReader, snapshotWriter;
static constexpr unsigned snapshotFrames=512;
static void snapshotProducer(void*) {
    for (unsigned i=1;i<=snapshotFrames;++i) {
        uint16_t a=(i*37)&4095;
        uint64_t t=UINT64_C(0xffffffff)+i*100;
        if(!snapshot.publish({uint8_t(i&15),a,uint16_t(4095-a),t},t)) abort();
        xTaskNotifyGive(snapshotReader);
        if(ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000))!=1) abort();
        snapshot.invalidate();
        xTaskNotifyGive(snapshotReader);
        if(ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000))!=1) abort();
    }
    vTaskDelete(nullptr);
}
static void testSnapshot(){
    Snapshot s{20000}, other{20000};
    NativeSentDecoder::Reading v{1,2,3,4};
    check(!s.read(100,v)&&v.capturedUs==4,"snapshot initially invalid");
    check(s.publish({0,123,456,100},100),"snapshot publish");
    check(other.publish({1,456,123,100},100),"independent snapshot");
    check(!s.read(99,v),"snapshot future read rejected");
    check(s.read(20100,v)&&v.capturedUs==100&&v.signal0==123&&v.signal1==456,"snapshot freshness boundary");
    check(!s.read(20101,v)&&v.capturedUs==100,"snapshot expired unchanged");
    s.invalidate();check(!s.read(101,v),"explicit invalidation");
    check(other.read(101,v)&&v.signal0==456,"other unaffected");
    check(!s.publish({0,123,456,100},101),"replay after loss rejected");
    check(!s.publish({0,123,456,99},101),"out of order rejected");
    check(s.publish({0,456,789,101},101),"new frame recovers");
    check(!s.publish({0,4096,1,102},102)&&!s.read(102,v),"invalid payload rejected");
    check(!s.publish({0,1,2,103},102),"future publish rejected");
    check(!s.publish({0,1,2,103},20104),"expired publish rejected");
    check(s.publish({0,1,2,104},104),"valid recovery");
    snapshotReader=xTaskGetCurrentTaskHandle();
    check(xTaskCreatePinnedToCore(snapshotProducer,"sent_snapshot",4096,nullptr,5,&snapshotWriter,1-xPortGetCoreID())==pdPASS,"snapshot writer");
    for(unsigned i=1;i<=snapshotFrames;++i){
        uint64_t t=UINT64_C(0xffffffff)+i*100;
        uint16_t a=(i*37)&4095;
        check(ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000))==1,"snapshot published notification");
        check(snapshot.read(t,v)&&v.capturedUs==t&&v.signal0==a&&v.signal1==4095-a&&v.status==(i&15),"cross core coherent tuple");
        check(snapshot.read(t+20000,v)&&v.capturedUs==t,"snapshot original acquisition time");
        check(!snapshot.read(t+20001,v),"snapshot cross core timeout");
        xTaskNotifyGive(snapshotWriter);
        check(ulTaskNotifyTake(pdTRUE,pdMS_TO_TICKS(1000))==1,"snapshot invalidated notification");
        check(!snapshot.read(t,v),"cross core invalidation");
        xTaskNotifyGive(snapshotWriter);
    }
    printf("NATIVE SENT SNAPSHOT PASS | frames=%u coherent tuples, freshness, replay rejection, invalidation\n",snapshotFrames);
}
}
extern "C" void app_main(){
    unsigned accepted=0;
    for(unsigned mode=0;mode<3;++mode)for(bool pause:{false,true}){
        Generator g;NativeSentDecoder::Reading v{};check(!g.decoder.read(g.t,v),"blank invalid");g.train(mode,pause);
        for(unsigned i=0;i<256;++i){unsigned a=(i*17)&4095,b=4095-a;check(g.frame(mode,a,b,i&3,false,pause)==1,"frame valid");g.expect(a,b,i&3);++accepted;}
        check(g.decoder.read(g.t,v)&&v.capturedUs==g.t,"last valid capture timestamp");
        const uint64_t lastValid=v.capturedUs;
        check(g.frame(mode,123,456,0,true,pause)<0,"CRC rejection");g.expect((255*17)&4095,4095-((255*17)&4095),3);
        check(g.decoder.read(g.t,v)&&v.capturedUs==lastValid,"CRC failure cannot refresh timestamp");
        check(g.decoder.read(lastValid+20000,v)&&v.capturedUs==lastValid,"repeated read preserves capture timestamp");
        check(!g.decoder.read(lastValid+20001,v),"expiry based on capture not read");
        check(!g.decoder.read(g.t+20001,v),"stale rejected");
        check(g.edge(12,SENT_FLAG_HW_OVERFLOW)<0,"overflow");check(!g.decoder.read(g.t,v),"overflow invalidates");g.train(mode,pause);
        check(g.decoder.pulse(100,0,g.t)<0,"nonmonotonic");check(!g.decoder.read(g.t,v),"nonmonotonic invalidates");g.train(mode,pause);
        g.t+=20001;check(g.edge(56)==0,"gap recalibration");check(!g.decoder.read(g.t,v),"gap invalidates");g.train(mode,pause);
        g.decoder.reset();check(!g.decoder.read(g.t,v),"reset invalidates");
    }
    testCapture();
    testQueue();
    testIrq();
    testSnapshot();
    printf("NATIVE SENT PASS | frames=%u checks=%u three CRC variants, pause, overflow, stale, resync\n",accepted,checks);fflush(stdout);
}
