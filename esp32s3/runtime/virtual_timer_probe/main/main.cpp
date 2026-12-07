#include "periodic_task.h"
#include "os_util.h"
#include "native_ts_activity.h"
#include "esp_timer.h"
#include "esp_log.h"
#include <atomic>
#include <cstdlib>
#include <inttypes.h>

static std::atomic<unsigned> checks{0};
static void check(bool ok) {
    auto n=++checks;
    if (!ok) { ESP_LOGE("vt", "failed check %u", n); std::abort(); }
}
class Probe final : public PeriodicTimerController {
public:
    explicit Probe(int period): period_(period) {}
    int getPeriodMs() override { return period_; }
    void PeriodicTask() override {
        check(xPortGetCoreID()==1 && !xPortInIsrContext());
        const auto now = esp_timer_get_time();
        if (calls.load()) {
            auto delta=now-last;
            check(delta>=int64_t(period_)*1000);
            auto late=uint32_t(delta-int64_t(period_)*1000);
            auto max=maxLate.load();
            if(late>max)maxLate.store(late);
        }
        last=now;
        ++calls;
    }
    std::atomic<unsigned> calls{0};
    std::atomic<uint32_t> maxLate{0};
private:
    const int period_;
    int64_t last=0;
};
static Probe fast(5), slow(50), odd(13);
static virtual_timer_t tickTimer;
static std::atomic<unsigned> tickCalls{0};
static int64_t tickStart;
static void tickCallback(void* timer,void* arg) {
    check(timer==&tickTimer && arg==&tickCalls);
    check(xPortGetCoreID()==1 && !xPortInIsrContext());
    check(esp_timer_get_time()-tickStart>=30000);
    ++tickCalls;
}
static void run(void*) {
    check(configTICK_RATE_HZ==100);
    fast.start();slow.start();odd.start();
    check(fast.calls.load()==1 && slow.calls.load()==1 && odd.calls.load()==1);
    chVTObjectInit(&tickTimer);
    for(unsigned i=0;i<16;++i) {
        tickStart=esp_timer_get_time();
        chVTSetAny(&tickTimer,3,tickCallback,&tickCalls);
        while(tickCalls.load()!=i+1) { check(esp_timer_get_time()-tickStart<1000000);vTaskDelay(1); }
        // Owner is lower priority than worker on the same core: callback returned.
    }
    check(getSecondsSinceChannelsRequest()==1073);
    check(nativeTsRecordChannelsRequest()==UINT32_MAX/4);
    check(getSecondsSinceChannelsRequest()==0);
    vTaskDelay(120);
    check(getSecondsSinceChannelsRequest()==1);
    const auto requestPeriod=nativeTsRecordChannelsRequest();
    check(requestPeriod>=1190000 && requestPeriod<1300000);
    check(getSecondsSinceChannelsRequest()==0);
    auto begin=esp_timer_get_time();
    while(fast.calls.load()<512 || slow.calls.load()<52 || odd.calls.load()<190) {
        check(esp_timer_get_time()-begin<10000000);vTaskDelay(1);
    }
    ESP_LOGI("vt","VIRTUAL TIMER PASS | checks=%u | fast=%u | slow=%u | odd=%u | tick=%u | ts_activity=PASS | max_late_us=%" PRIu32,
             checks.load(),fast.calls.load(),slow.calls.load(),odd.calls.load(),tickCalls.load(),fast.maxLate.load());
    vTaskDelete(nullptr);
}
extern "C" void app_main() {
    if(xTaskCreatePinnedToCore(run,"vt_owner",8192,nullptr,5,nullptr,1)!=pdPASS)std::abort();
}
