#include "bench_wifi.h"

#include <cstring>
#include <cerrno>
#include <cstdlib>
#include <unistd.h>
#include <cstdint>
#include "esp_wifi.h"
#include "sdkconfig.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "lwip/tcp.h"

namespace {
constexpr char signature[] = "rusEFI ESP32-S3 R12 bench";
constexpr char version[] = "rusEFI ESP32-S3 R26 primary phase and trigger input bench";
constexpr char ssid[] = "rusEFI-S3";
constexpr unsigned port = 29001, outputSize = 80;
constexpr uint8_t page[] = {12,0,0,0};
constexpr char tag[] = "TS-WiFi";
uint32_t crc(const uint8_t* p, size_t n) {
    uint32_t v=0xffffffffu;
    while(n--) {
        v ^= *p++;
        for(unsigned b=0;b<8;b++) v=(v>>1)^((v&1u)?0xedb88320u:0u);
    }
    return ~v;
}
uint16_t le16(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1])<<8); }
uint32_t be32(const uint8_t* p) {
    return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];
}
void put32(uint8_t* p,uint32_t v) { for(unsigned i=0;i<4;i++) p[i]=uint8_t(v>>(8*i)); }
void putbe32(uint8_t* p,uint32_t v) { for(unsigned i=0;i<4;i++) p[i]=uint8_t(v>>(24-8*i)); }
bool recvAll(int fd,uint8_t* p,size_t n) {
    while(n) {
        int k=recv(fd,p,n,0);
        if(k<0 && errno==EINTR) continue;
        if(k<=0) {
            if(k==0) ESP_LOGI(tag,"TCP receive EOF");
            else ESP_LOGW(tag,"TCP receive failed | errno=%d | remaining=%u",errno,unsigned(n));
            return false;
        }
        p+=k;n-=size_t(k);
    }
    return true;
}
bool sendAll(int fd,const void* data,size_t n) {
    auto p=static_cast<const uint8_t*>(data);
    while(n) {
        int k=send(fd,p,n,0);
        if(k<0 && errno==EINTR) continue;
        if(k<=0) {
            if(k==0) ESP_LOGW(tag,"TCP send returned zero");
            else ESP_LOGW(tag,"TCP send failed | errno=%d | remaining=%u",errno,unsigned(n));
            return false;
        }
        p+=k;n-=size_t(k);
    }
    return true;
}
bool reply(int fd,uint8_t status,const uint8_t* data=nullptr,size_t n=0) {
    if(n>outputSize) return false;
    uint8_t frame[2+1+outputSize+4]{};
    frame[0]=uint8_t((n+1)>>8);frame[1]=uint8_t(n+1);frame[2]=status;
    if(n) memcpy(frame+3,data,n);
    putbe32(frame+3+n,crc(frame+2,n+1));
    return sendAll(fd,frame,n+7);
}
bool stringReply(int fd,const char* s) {
    return reply(fd,0,reinterpret_cast<const uint8_t*>(s),strlen(s)+1);
}
uint32_t requests=0,outputPolls=0;
portMUX_TYPE pollMux=portMUX_INITIALIZER_UNLOCKED;
bool handle(int fd,const uint8_t* p,size_t n,bool& outputRequest) {
    ++requests;
    switch(p[0]) {
    case 'S': case 'Q': return n==1?stringReply(fd,signature):reply(fd,0x80);
    case 'V': return n==1?stringReply(fd,version):reply(fd,0x80);
    case 'F': return stringReply(fd,"001");
    case 'e': return reply(fd,0);
    case 'L': {const uint8_t no=0;return reply(fd,0,&no,1);}
    case 'O': case 'A': {
        unsigned off=0,count=outputSize;
        if(p[0]=='O' && n==5) { off=le16(p+1);count=le16(p+3); }
        else if(n!=1) return reply(fd,0x80);
        if(off>outputSize || count>outputSize-off) return reply(fd,0x84);
        outputRequest=true;
        portENTER_CRITICAL(&pollMux);
        ++outputPolls;
        portEXIT_CRITICAL(&pollMux);
        auto t=readBenchTelemetry();
        const uint32_t fields[]={t.seconds,t.rpm,t.assertions,t.callbacks,t.lateTicks,t.internalHeap,t.psram,t.stage,requests,t.injectorChecks,t.pulseUs,t.stressCallbacks,t.stressLate,t.continuousCount,t.continuousLate,t.over5,t.over10,t.loadCount,t.pollDelta,t.loadPulse};
        uint8_t out[outputSize];
        for(unsigned i=0;i<20;i++) put32(out+4*i,fields[i]);
        return reply(fd,0,out+off,count);
    }
    case 'R': case 'k': case 'K': {
        if(n!=7) return reply(fd,0x80);
        const unsigned pg=le16(p+1),off=le16(p+3),count=le16(p+5);
        if(pg!=0 || off>sizeof(page) || count>sizeof(page)-off) return reply(fd,0x84);
        if(p[0]=='R') return reply(fd,0,page+off,count);
        uint8_t out[4];putbe32(out,crc(page+off,count));return reply(fd,0,out,4);
    }
    default: return reply(fd,0x83); // no tune writes, burn, actuator commands
    }
}
void client(int fd) {
    timeval timeout{5,0};
    if(setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout))!=0) ESP_LOGW(tag,"SO_RCVTIMEO failed: %d",errno);
    if(setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout))!=0) ESP_LOGW(tag,"SO_SNDTIMEO failed: %d",errno);
    int yes=1;
    if(setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof(yes))!=0) ESP_LOGW(tag,"TCP_NODELAY failed: %d",errno);
    uint8_t p[1024+4];
    int64_t lastPollReceived=0,lastPollReplied=0;
    unsigned otherFrames=0;
    while(true) {
        const int64_t waitingSince=esp_timer_get_time();
        uint8_t h[2];
        if(!recvAll(fd,h,1)) return;
        const int64_t firstByte=esp_timer_get_time();
        if(h[0]=='S'||h[0]=='Q') {++otherFrames;if(!sendAll(fd,signature,sizeof(signature)))return;continue;}
        if(h[0]=='F') {++otherFrames;if(!sendAll(fd,"001",3))return;continue;}
        if(!recvAll(fd,h+1,1)) return;
        unsigned n=(unsigned(h[0])<<8)|h[1];
        if(!n||n>1024) return;
        if(!recvAll(fd,p,n+4)) return;
        const int64_t received=esp_timer_get_time();
        if(crc(p,n)!=be32(p+n)) {++otherFrames;ESP_LOGW(tag,"TCP frame CRC mismatch | bytes=%u",n);if(!reply(fd,0x82))return;continue;}
        bool outputRequest=false;
        if(!handle(fd,p,n,outputRequest))return;
        const int64_t replied=esp_timer_get_time();
        // Diagnostics are confined to core 0 and only logged for long delays.
        // A successful send is an enqueue into TCP, not proof of peer receipt.
        if(outputRequest){
            if(lastPollReceived&&received-lastPollReceived>=250000){
                ESP_LOGW(tag,"POLL GAP | request gap=%lld us | since prior reply=%lld us | first-byte wait=%lld us | frame remainder=%lld us | reply enqueue=%lld us | other frames=%u",
                    (long long)(received-lastPollReceived),(long long)(received-lastPollReplied),(long long)(firstByte-waitingSince),(long long)(received-firstByte),(long long)(replied-received),otherFrames);
            }
            lastPollReceived=received;lastPollReplied=replied;otherFrames=0;
        }else ++otherFrames;
        if(replied-received>=250000) ESP_LOGW(tag,"SLOW REPLY | command=0x%02x | enqueue=%lld us",unsigned(p[0]),(long long)(replied-received));
    }
}
void server(void*) {
    for(;;) {
        int listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(listener>=0) {
            int yes=1;setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
            sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(port);addr.sin_addr.s_addr=htonl(INADDR_ANY);
            if(bind(listener,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))==0 && listen(listener,1)==0) {
                ESP_LOGI(tag,"TunerStudio TCP listening on port %u",port);
                for(;;) {
                    int fd=accept(listener,nullptr,nullptr);
                    if(fd<0)break;
                    ESP_LOGI(tag,"Client connected");
                    client(fd);close(fd);
                    ESP_LOGI(tag,"Client disconnected");
                }
            }
            close(listener);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
}
uint32_t benchOutputPolls(){portENTER_CRITICAL(&pollMux);const auto count=outputPolls;portEXIT_CRITICAL(&pollMux);return count;}
void startBenchWifi() {
#if defined(CONFIG_ESP_WIFI_TASK_PINNED_TO_CORE_0) && defined(CONFIG_ESP_TIMER_ISR_AFFINITY_CPU0)
    ESP_LOGI(tag,"Core affinity | Wi-Fi=0 | lwIP=%d | esp_timer task=%d | esp_timer ISR=0",
        (int)CONFIG_LWIP_TCPIP_TASK_AFFINITY,(int)CONFIG_ESP_TIMER_TASK_AFFINITY);
#else
    ESP_LOGW(tag,"Wi-Fi or esp_timer ISR affinity is not core 0; apply configure_r19.py before comparing.");
#endif
    if(CONFIG_LWIP_TCPIP_TASK_AFFINITY!=0)ESP_LOGW(tag,"lwIP not pinned to core 0; apply configure_r19.py before comparing.");
    // Initialize NVS for PHY calibration; never erase existing NVS contents.
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_t* ap=esp_netif_create_default_wifi_ap();
    if(!ap)abort();
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable=0;
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    wifi_config_t wc{};
    memcpy(wc.ap.ssid,ssid,sizeof(ssid)-1);
    wc.ap.ssid_len=sizeof(ssid)-1;
    wc.ap.channel=6;wc.ap.authmode=WIFI_AUTH_OPEN;wc.ap.max_connection=1;
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP,&wc));
    ESP_ERROR_CHECK(esp_wifi_start());
    esp_netif_ip_info_t ip{};
    ESP_ERROR_CHECK(esp_netif_get_ip_info(ap,&ip));
    ESP_LOGI(tag,"AP %s, IP " IPSTR ", TCP %u (read-only)",ssid,IP2STR(&ip.ip),port);
    // Bench experiment: give the socket service precedence over ordinary
    // background tasks, while keeping it on core 0 below the Wi-Fi driver.
    ESP_LOGI(tag,"TCP service priority=8 | core=0 | poll gap diagnostics enabled");
    if(xTaskCreatePinnedToCore(server,"ts_wifi",6144,nullptr,8,nullptr,0)!=pdPASS)abort();
}
