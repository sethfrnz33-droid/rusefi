// Offline higher-speed trigger and concurrent TunerStudio regression. Never flash.
// Reuse the R77 startup fixture but replace its test task, not any engine code.
#define startNativeTsLoopbackRegression startRunningTriggerRegression
#include "r75_startup_owner.cpp"
#undef startNativeTsLoopbackRegression
#include "engine_controller.h"
#include "trigger_central.h"
#include "trigger_emulator_algo.h"
#include "native_startup_audit.h"
#include "esp_timer.h"
#include <cmath>
#include <atomic>

std::atomic<unsigned> r78LoadStage{0};
std::atomic<bool> r78LoadReady{false}, r78LoadDone{false};
void startR78TriggerTcpLoad();

namespace {
namespace audit = rusefi::esp32s3::startup_audit;
constexpr char tag[] = "running-trigger";
TaskHandle_t worker;
esp_timer_handle_t timer;
void require(bool ok, const char* why) {
    if (!ok) { ESP_LOGE(tag,"FAIL: %s",why); std::abort(); }
}
void wake(void*) { xTaskNotifyGive(worker); }
void waitUntil(efitick_t target) {
    for (;;) {
        const auto left=target-getTimeNowNt();
        if(left<=0) return;
        ESP_ERROR_CHECK(esp_timer_start_once(timer, (left+US_TO_NT_MULTIPLIER-1)/US_TO_NT_MULTIPLIER));
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
    }
}
void task(void*) {
    while (!audit::configInitialized.load(std::memory_order_acquire) || !audit::main.load()) vTaskDelay(1);
    worker=xTaskGetCurrentTaskHandle();
    esp_timer_create_args_t args{}; args.callback=wake; args.name="synthetic_edge";
    ESP_ERROR_CHECK(esp_timer_create(&args,&timer));
    auto& tc=engine->triggerCentral;
    const auto& shape=tc.triggerShape;
    require(shape.getSize()>0&&!shape.shapeDefinitionError,"default shape");
    // Register RPM without a physical input, as the original self-stimulator does.
    engine->rpmCalculator.Register();
    ESP_LOGI(tag,"SHAPE phases=%u cycle_deg=%u",unsigned(shape.getSize()),unsigned(shape.getCycleDuration()));
    const auto oldFast=audit::fast.load(), oldMain=audit::main.load();
    unsigned edges=0; efitick_t maxLate=0;
    startR78TriggerTcpLoad();
    while(!r78LoadReady.load(std::memory_order_acquire))vTaskDelay(1);
    auto start=getTimeNowNt()+US2NT(20000);
    constexpr unsigned cycles=30;
    unsigned stage=0;
    for (unsigned rpm:{600u,1500u,3000u,9000u}) {
        r78LoadStage.store(++stage,std::memory_order_release);
        maxLate=0;
        const double cycleNt=double(shape.getCycleDuration())*60000000.0*US_TO_NT_MULTIPLIER/(360.0*rpm);
        const auto stageEdges=edges;
        for(unsigned rev=0;rev<cycles;rev++) for(unsigned j=0;j<shape.getSize();j++) {
            const auto stamp=start+static_cast<efitick_t>(std::llround((rev+double(shape.wave.getSwitchTime(j)))*cycleNt));
            waitUntil(stamp);
            const auto late=getTimeNowNt()-stamp; if(late>maxLate)maxLate=late;
            for(unsigned ch=0;ch<2;ch++) {
                if(!needEvent(j,shape.wave,ch))continue;
                bool rising=shape.wave.getChannelState(ch,j)==TriggerValue::RISE;
                rising ^= ch==0?engineConfiguration->invertPrimaryTriggerSignal:engineConfiguration->invertSecondaryTriggerSignal;
                handleShaftSignal(ch,rising,stamp); ++edges;
            }
            require(!hasFirmwareError(),"firmware error during trigger feed");
        }
        float actual=engine->rpmCalculator.getCachedRpm();
        ESP_LOGI(tag,"RPM expected=%u actual=%d synchronized=%d edges=%u max_late_ticks=%lld",rpm,int(actual),int(tc.triggerState.getShaftSynchronized()),edges-stageEdges,(long long)maxLate);
        require(tc.triggerState.getShaftSynchronized(),"shaft synchronization");
        require(std::isfinite(actual)&&std::abs(actual-rpm)<=rpm*0.05f,"RPM tolerance");
        start+=static_cast<efitick_t>(std::llround(cycles*cycleNt));
    }
    vTaskDelay(pdMS_TO_TICKS(2000));
    r78LoadStage.store(5,std::memory_order_release);
    while(!r78LoadDone.load(std::memory_order_acquire))vTaskDelay(1);
    const auto stopped=engine->rpmCalculator.getCachedRpm();
    ESP_LOGI(tag,"STOP rpm=%d fast=%u main=%u",int(stopped),unsigned(audit::fast.load()-oldFast),unsigned(audit::main.load()-oldMain));
    require(stopped==0,"RPM timeout");
    require(audit::fast.load()>oldFast && audit::main.load()>oldMain && !hasFirmwareError(),"control loop progress");
    ESP_ERROR_CHECK(esp_timer_delete(timer));
    ESP_LOGI(tag,"TRIGGER TCP LOAD PASS | edges=%u | synthetic timestamps; no physical I/O",edges);
    vTaskDelete(nullptr);
}
}
void startRunningTriggerRegression() {
    if(xTaskCreatePinnedToCore(task,"running_trigger",12288,nullptr,4,nullptr,1)!=pdPASS)std::abort();
}
