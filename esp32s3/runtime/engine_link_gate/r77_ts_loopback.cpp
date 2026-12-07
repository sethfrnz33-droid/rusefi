// Actual lwIP TCP and original rusEFI TS protocol regression. Never flash.
#if !defined(RUSEFI_NATIVE_TS_AUDIT) || EFI_PROD_CODE || EFI_SIMULATOR || !EFI_TUNER_STUDIO
#error "Offline native TS integration regression only"
#endif
#include "native_ts_socket.h"
#include "native_startup_audit.h"
#include "signature.h"
#include "tunerstudio.h"
#include "live_data.h"
#include "extra_flash_pages.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "lwip/tcp.h"
#include <atomic>
#include <cstring>
#include <cstdlib>
#include <cerrno>

namespace {
namespace audit=rusefi::esp32s3::startup_audit;
constexpr const char* tag="ts-loopback";
constexpr unsigned port=29001;
std::atomic<bool> listening{false};
unsigned checks=0;
void require(bool ok) {
    ++checks;
    if (!ok) { ESP_LOGE(tag,"check failed | index=%u",checks); std::abort(); }
}
uint32_t referenceCrc(const uint8_t* p,size_t n) {
    uint32_t v=0xffffffffu;
    while (n--) { v^=*p++; for (unsigned j=0;j<8;j++) v=(v>>1)^((v&1)?0xedb88320u:0u); }
    return ~v;
}
void put16(uint8_t* p,unsigned v) {p[0]=v;p[1]=v>>8;}
void put32(uint8_t* p,uint32_t v) {for(unsigned i=0;i<4;i++)p[i]=v>>(8*i);}
void putBe32(uint8_t* p,uint32_t v) {for(unsigned i=0;i<4;i++)p[i]=v>>(24-8*i);}
uint32_t be32(const uint8_t* p) {return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
void sendExact(int fd,const uint8_t* p,size_t n) {
    while(n) {int v=send(fd,p,n,0);if(v<0&&errno==EINTR)continue;require(v>0);p+=v;n-=v;}
}
void recvExact(int fd,uint8_t* p,size_t n) {
    while(n) {int v=recv(fd,p,n,0);if(v<0&&errno==EINTR)continue;require(v>0);p+=v;n-=v;}
}
struct Response {uint8_t body[TS_TOTAL_OUTPUT_SIZE+1]; size_t n=0;};
Response response;
void request(int fd,const uint8_t* payload,size_t size,uint8_t status,size_t expectedSize,bool bad=false,bool split=false) {
    uint8_t frame[64]{};require(size+6<=sizeof(frame));frame[0]=size>>8;frame[1]=size;
    memcpy(frame+2,payload,size);putBe32(frame+2+size,referenceCrc(payload,size)^(bad?1u:0u));
    if(split) {sendExact(fd,frame,1);sendExact(fd,frame+1,2);sendExact(fd,frame+3,size+3);}
    else sendExact(fd,frame,size+6);
    uint8_t h[2];recvExact(fd,h,2);response.n=(unsigned(h[0])<<8)|h[1];
    require(response.n==expectedSize+1 && response.n<=sizeof(response.body));
    recvExact(fd,response.body,response.n);uint8_t c[4];recvExact(fd,c,4);
    require(be32(c)==referenceCrc(response.body,response.n));require(response.body[0]==status);
}
void command(int fd,uint8_t c,uint8_t status,size_t n) {request(fd,&c,1,status,n);}
void page(int fd,uint8_t cmd,uint16_t id,uint16_t off,uint16_t size,uint8_t status,size_t n) {
    uint8_t p[7]={cmd};put16(p+1,id);put16(p+3,off);put16(p+5,size);request(fd,p,sizeof(p),status,n);
}
void output(int fd,unsigned off,unsigned n,uint8_t status=0,bool bad=false,bool split=false) {
    uint8_t p[5]={'O'};put16(p+1,off);put16(p+3,n);request(fd,p,sizeof(p),status,status?0:n,bad,split);
}
int connectClient() {
    int fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);require(fd>=0);
    timeval timeout{5,0};int yes=1;
    require(!setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout)));
    require(!setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout)));
    require(!setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof(yes)));
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(port);addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    require(!connect(fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)));return fd;
}
void hello(int fd) {
    const uint8_t q='Q';sendExact(fd,&q,1);const size_t len=strlen(getTsSignature())+1;
    recvExact(fd,response.body,len);require(!memcmp(response.body,getTsSignature(),len));
    command(fd,'S',0,len);require(!memcmp(response.body+1,getTsSignature(),len));
}
void server(void*) {
    int listener=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(listener<0)std::abort();
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(port);addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(bind(listener,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))||listen(listener,1))std::abort();
    listening.store(true,std::memory_order_release);
    for (;;) {int fd=accept(listener,nullptr,nullptr);if(fd<0)std::abort();nativeTsServeSocket(fd);}
}
void client(void*) {
    // Wait until the actual original startup and control callbacks run.
    while(!audit::configInitialized.load(std::memory_order_acquire)||!audit::main.load())vTaskDelay(1);
    ESP_ERROR_CHECK(esp_netif_init());
    require(xTaskCreatePinnedToCore(server,"ts_server",12288,nullptr,4,nullptr,1)==pdPASS);
    while(!listening.load(std::memory_order_acquire))vTaskDelay(1);
    const auto list=getLiveDataFragments();size_t total=0;
    for(size_t i=0;i<list.count;i++)total+=list.fragments[i].size;
    ESP_LOGI(tag,"ABI | fragments=%u bytes=%u expected=%u",unsigned(list.count),unsigned(total),TS_TOTAL_OUTPUT_SIZE);
    require(total==TS_TOTAL_OUTPUT_SIZE);
    const auto originalCrc=referenceCrc(reinterpret_cast<const uint8_t*>(engineConfiguration),sizeof(persistent_config_s));
    int fd=connectClient();hello(fd);
    uint8_t f='F';sendExact(fd,&f,1);recvExact(fd,response.body,3);require(!memcmp(response.body,"001",3));
    output(fd,0,128,0,false,true);command(fd,'A',0,TS_TOTAL_OUTPUT_SIZE);
    const auto rpmOffset=offsetof(output_channels_s,RPMValue);require(rpmOffset+2<=TS_TOTAL_OUTPUT_SIZE);
    require(response.body[1+rpmOffset]==0&&response.body[2+rpmOffset]==0); // no trigger / no hardware
    page(fd,'R',TS_PAGE_SETTINGS,0,128,0,128);
    require(!memcmp(response.body+1,engineConfiguration,128));
    page(fd,'k',TS_PAGE_SETTINGS,0,128,0,4);require(be32(response.body+1)==referenceCrc(reinterpret_cast<const uint8_t*>(engineConfiguration),128));
    page(fd,'R',TS_PAGE_SECOND_TABLES,0,64,0,64);require(!memcmp(response.body+1,getExtraPageAddr(EFI_SECOND_TABLES_RECORD_ID),64));
    page(fd,'R',TS_PAGE_LUA,0,64,0,64);require(!memcmp(response.body+1,getExtraPageAddr(EFI_LUA_PAGE_RECORD_ID),64));
    page(fd,'R',TS_PAGE_LTFT_TRIMS,0,16,0,16);
    page(fd,'R',TS_PAGE_SCATTER_OFFSETS,0,16,0,16);
    page(fd,'R',0xffff,0,0,TS_RESPONSE_OUT_OF_RANGE,0);
    output(fd,TS_TOTAL_OUTPUT_SIZE,1,TS_RESPONSE_OUT_OF_RANGE);
    uint8_t wide[13]={'('};put32(wide+1,TS_PAGE_SETTINGS);put32(wide+5,0xffffffff);put32(wide+9,2);request(fd,wide,sizeof(wide),TS_RESPONSE_OUT_OF_RANGE,0);
    command(fd,'R',TS_RESPONSE_UNDERRUN,0);
    command(fd,0x99,TS_RESPONSE_UNRECOGNIZED_COMMAND,0);
    command(fd,'C',TS_RESPONSE_UNRECOGNIZED_COMMAND,0);command(fd,'B',TS_RESPONSE_UNRECOGNIZED_COMMAND,0);
    output(fd,0,128,TS_RESPONSE_CRC_FAILURE,true);output(fd,0,128);
    require(referenceCrc(reinterpret_cast<const uint8_t*>(engineConfiguration),sizeof(persistent_config_s))==originalCrc);
    ESP_LOGI(tag,"PROTOCOL PASS | real signature, 5 pages, CRC, bounds, unknown/write refusal and recovery");
    const uint32_t oldFast=audit::fast.load(),oldSlow=audit::slow.load(),oldMain=audit::main.load();
    constexpr unsigned polls=256;int64_t totalUs=0,maxUs=0;auto start=esp_timer_get_time();TickType_t wake=xTaskGetTickCount();
    for(unsigned i=0;i<polls;i++) {
        auto t=esp_timer_get_time();output(fd,0,128);auto elapsed=esp_timer_get_time()-t;
        totalUs+=elapsed;maxUs=std::max(maxUs,elapsed);vTaskDelayUntil(&wake,1);
    }
    auto elapsed=esp_timer_get_time()-start;
    const auto fast=audit::fast.load()-oldFast,slow=audit::slow.load()-oldSlow,main=audit::main.load()-oldMain;
    require(fast>0&&slow>0&&main>0&&!hasFirmwareError());
    ESP_LOGI(tag,"LOAD PASS | polls=%u elapsed_us=%lld mean_us=%lld max_us=%lld fast=%u slow=%u main=%u",polls,(long long)elapsed,(long long)(totalUs/polls),(long long)maxUs,unsigned(fast),unsigned(slow),unsigned(main));
    close(fd);fd=connectClient();hello(fd);output(fd,0,128);
    const uint8_t invalidLength[2]={0,0};sendExact(fd,invalidLength,2);
    // A synchronized invalid-length request may first produce its error frame;
    // the server then closes the connection rather than scanning stale bytes.
    recvExact(fd,response.body,7);require(response.body[2]==TS_RESPONSE_OUT_OF_RANGE);
    require(recv(fd,response.body,1,0)==0);close(fd);
    fd=connectClient();hello(fd);output(fd,0,128);close(fd);
    ESP_LOGI(tag,"NATIVE TS TCP PASS | checks=%u | loopback only; no RF or physical I/O",checks);
    vTaskDelete(nullptr);
}
}
void startNativeTsLoopbackRegression() {
    if(xTaskCreatePinnedToCore(client,"ts_client",8192,nullptr,3,nullptr,0)!=pdPASS)std::abort();
}
