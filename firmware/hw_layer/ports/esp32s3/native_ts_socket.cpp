#include "pch.h"
#include "native_ts_socket.h"
#include "tunerstudio.h"
#include "native_startup_audit.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "lwip/sockets.h"
#include "lwip/tcp.h"
#include <cerrno>
#include <cstring>
#include <cstdlib>

#if !defined(RUSEFI_NATIVE_TS_AUDIT) || EFI_PROD_CODE || EFI_SIMULATOR || !EFI_TUNER_STUDIO
#error "Native TS offline audit only"
#endif
namespace {
constexpr const char* tag = "native-ts";
constexpr unsigned port = 29001;
// Maximum current telemetry response fits in one packet staging buffer. Other
// larger legal responses stream in bounded pieces. No per-frame allocation.
class SocketTsChannel final : public TsChannelBase {
public:
    explicit SocketTsChannel(int fd) : TsChannelBase("Native TCP audit"), fd_(fd) {
        int yes=1;
        timeval sendTimeout{5,0};
        if (setsockopt(fd_, IPPROTO_TCP, TCP_NODELAY, &yes, sizeof(yes)) ||
            setsockopt(fd_, SOL_SOCKET, SO_SNDTIMEO, &sendTimeout, sizeof(sendTimeout))) stop();
    }
    ~SocketTsChannel() { stop(); }
    bool isReady() const override { return fd_ >= 0; }
    void stop() override {
        if (fd_ >= 0) { shutdown(fd_, SHUT_RDWR); close(fd_); fd_=-1; }
        txSize_=0; in_sync=false;
    }
    size_t readTimeout(uint8_t* buffer, size_t size, int timeout) override {
        if (!isReady() || timeout < 0) return 0;
        // Existing TS timeouts use native RTOS ticks. Use one absolute
        // deadline per exact read rather than resetting it for each fragment.
        const int64_t deadline = esp_timer_get_time() + int64_t(timeout)*1000000/configTICK_RATE_HZ;
        size_t received=0;
        while (received<size && isReady()) {
            int64_t left=deadline-esp_timer_get_time();
            if (left<=0) break;
            timeval wait{static_cast<long>(left/1000000),static_cast<long>(left%1000000)};
            if (setsockopt(fd_,SOL_SOCKET,SO_RCVTIMEO,&wait,sizeof(wait))) { stop(); break; }
            int n=recv(fd_,buffer+received,size-received,0);
            if (n>0) { received+=static_cast<size_t>(n); continue; }
            if (n<0 && errno==EINTR) continue;
            if (n<0 && (errno==EAGAIN || errno==EWOULDBLOCK)) break;
            stop(); break;
        }
        return received;
    }
    void write(const uint8_t* data, size_t size, bool end) override {
        while (size && isReady()) {
            const auto n=std::min(size,sizeof(tx_)-txSize_);
            memcpy(tx_+txSize_,data,n); txSize_+=n; data+=n; size-=n;
            if (txSize_==sizeof(tx_)) flush();
        }
        if (end) flush();
    }
    void flush() override {
        size_t sent=0;
        while (sent<txSize_ && isReady()) {
            const int n=send(fd_,tx_+sent,txSize_-sent,0);
            if (n>0) { sent+=static_cast<size_t>(n); continue; }
            if (n<0 && errno==EINTR) continue;
            stop(); return;
        }
        txSize_=0;
    }
private:
    int fd_;
    size_t txSize_=0;
    uint8_t tx_[TS_TOTAL_OUTPUT_SIZE+7];
};
void wifiServer(void*) {
    // Protocol processing is on engine core 1 at lower priority than the
    // scheduler; Wi-Fi and lwIP remain on core 0 (SDK affinity settings).
    for (;;) {
        int listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if (listener>=0) {
            int yes=1;
            sockaddr_in addr{}; addr.sin_family=AF_INET; addr.sin_port=htons(port); addr.sin_addr.s_addr=htonl(INADDR_ANY);
            if (!setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes)) &&
                !bind(listener,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)) && !listen(listener,1)) {
                ESP_LOGI(tag,"TunerStudio TCP listening | port=%u | read-only audit",port);
                for (;;) {
                    int fd=accept(listener,nullptr,nullptr);
                    if (fd<0) { if (errno==EINTR) continue; break; }
                    nativeTsServeSocket(fd);
                }
            }
            close(listener);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
}
void nativeTsServeSocket(int fd) {
    if (fd<0) return;
    if (xPortInIsrContext() || xPortGetCoreID()!=1 ||
        !rusefi::esp32s3::startup_audit::configInitialized.load(std::memory_order_acquire)) {
        close(fd); std::abort();
    }
    SocketTsChannel channel(fd);
    while (channel.isReady()) nativeTsProcessOne(&channel);
}
void nativeTsStartWifiAudit() {
    if (!rusefi::esp32s3::startup_audit::configInitialized.load(std::memory_order_acquire)) std::abort();
    // Preserve the proven bench AP identity and port; do not erase NVS.
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    auto* ap=esp_netif_create_default_wifi_ap();
    if (!ap) std::abort();
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT(); cfg.nvs_enable=0;
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    wifi_config_t wc{}; constexpr char ssid[]="rusEFI-S3";
    memcpy(wc.ap.ssid,ssid,sizeof(ssid)-1); wc.ap.ssid_len=sizeof(ssid)-1;
    wc.ap.channel=6; wc.ap.authmode=WIFI_AUTH_OPEN; wc.ap.max_connection=1;
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP,&wc));
    ESP_ERROR_CHECK(esp_wifi_start());
    if (xTaskCreatePinnedToCore(wifiServer,"native_ts",8192,nullptr,4,nullptr,1)!=pdPASS) std::abort();
}
