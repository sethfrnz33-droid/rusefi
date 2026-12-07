// Reuse the R77 real TCP framing/CRC client and server, replacing its test entry.
#define startNativeTsLoopbackRegression unusedR77LoopbackEntry
#include "r77_ts_loopback.cpp"
#undef startNativeTsLoopbackRegression
extern std::atomic<unsigned> r78LoadStage;
extern std::atomic<bool> r78LoadReady, r78LoadDone;
namespace {
void triggerLoadClient(void*) {
    ESP_ERROR_CHECK(esp_netif_init());
    require(xTaskCreatePinnedToCore(server,"ts_server",12288,nullptr,4,nullptr,1)==pdPASS);
    while(!listening.load(std::memory_order_acquire))vTaskDelay(1);
    int fd=connectClient();hello(fd);
    constexpr auto off=offsetof(output_channels_s,RPMValue);
    static_assert(off+2<=128);
    constexpr unsigned expected[]={0,600,1500,3000,9000,0};
    unsigned matches[6]{}, polls=0;
    int64_t maxUs=0;
    TickType_t wake=xTaskGetTickCount();
    r78LoadReady.store(true,std::memory_order_release);
    for(;;) {
        const unsigned before=r78LoadStage.load(std::memory_order_acquire);
        const auto start=esp_timer_get_time();
        output(fd,0,128);
        maxUs=std::max(maxUs,esp_timer_get_time()-start);
        ++polls;
        const unsigned after=r78LoadStage.load(std::memory_order_acquire);
        unsigned rpm=unsigned(response.body[1+off])|(unsigned(response.body[2+off])<<8);
        if(before==after && after<6 && std::abs(int(rpm)-int(expected[after]))<=int(expected[after]/20))++matches[after];
        if(after==5 && matches[5])break;
        // Bounded ramp adds virtual runtime; retain a finite request budget.
        require(polls<30000);
        vTaskDelayUntil(&wake,1);
    }
    for(unsigned i=1;i<=5;i++)require(matches[i]>0);
    close(fd);
    ESP_LOGI("trigger-tcp","TELEMETRY PASS polls=%u matches=%u/%u/%u/%u/%u max_us=%lld",polls,matches[1],matches[2],matches[3],matches[4],matches[5],(long long)maxUs);
    r78LoadDone.store(true,std::memory_order_release);
    vTaskDelete(nullptr);
}
}
void startR78TriggerTcpLoad() {
    if(xTaskCreatePinnedToCore(triggerLoadClient,"trigger_ts",8192,nullptr,3,nullptr,0)!=pdPASS)std::abort();
}
