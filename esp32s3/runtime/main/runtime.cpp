#include "pch.h"
#include <cstdarg>
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "second_tables.h"
#include "extra_flash_pages.h"
// Actual upstream binary tune structures. Proteus layout is a virtual ABI
// fixture, not an ESP32 PCB pin mapping. Never apply this zero tune to outputs.
persistent_config_container_s persistentState{};
static engine_configuration_s active{};
engine_configuration_s& activeConfiguration=active;
efitimeus_t getTimeNowUs(){return esp_timer_get_time();}
efitick_t getTimeNowNt(){return getTimeNowUs()*US_TO_NT_MULTIPLIER;}
void efiPrintf(const char* fmt,...){va_list a;va_start(a,fmt);std::vprintf(fmt,a);va_end(a);std::puts("");}
void firmwareError(ObdCode,const char* fmt,...){va_list a;va_start(a,fmt);std::vfprintf(stderr,fmt,a);va_end(a);std::abort();}
unsigned runSensorRegistryChecks();
unsigned runModuleChecks();
// Validate the original persisted binary layout in memory. No tune is
// loaded into an engine or written to flash by this foundation test.
unsigned runTuneAbiChecks(){
    auto& state=persistentState;
    state.size=sizeof(persistent_config_s);
    state.persistentConfiguration.engineConfiguration.cylindersCount=8;
    state.persistentConfiguration.engineConfiguration.displacement=6.2f;
    state.crc=state.getCrc();
    unsigned checks=0;
    auto require=[&](bool ok){++checks;if(!ok)std::abort();};
    require(state.size==17816);require(state.getCrc()==state.crc);
    // All single-bit flips at representative offsets must change CRC.
    auto* bytes=reinterpret_cast<unsigned char*>(&state.persistentConfiguration);
    for(size_t i=0;i<sizeof(persistent_config_s);i+=17){
        for(unsigned bit=0;bit<8;bit++){
            bytes[i]^=1u<<bit;require(state.getCrc()!=state.crc);bytes[i]^=1u<<bit;
        }
        if(i%544==0)vTaskDelay(1);
    }
    require(state.getCrc()==state.crc);state={};
    return checks;
}
// Original extra-page CRC container, checked exhaustively in RAM, no storage writes.
unsigned runPage4AbiChecks(){
    ExtraPageContainer<page4_s,1> page{};
    static_assert(sizeof(page)==1280);
    static_assert(offsetof(decltype(page),data)==4);
    static_assert(offsetof(decltype(page),crc)==1272);
    unsigned checks=0;
    auto require=[&](bool ok){++checks;if(!ok)std::abort();};
    require(!page.isValid());
    page.prepareForStorage();require(page.isValid());
    auto* bytes=reinterpret_cast<unsigned char*>(&page.data);
    for(size_t i=0;i<sizeof(page4_s);++i){
        for(unsigned bit=0;bit<8;++bit){
            bytes[i]^=1u<<bit;require(!page.isValid());bytes[i]^=1u<<bit;
        }
        if(i%32==0)vTaskDelay(1);
    }
    require(page.isValid());
    ++page.version;require(!page.isValid());--page.version;
    page.crc^=1;require(!page.isValid());page.crc^=1;
    require(page.isValid());
    return checks;
}
extern "C" void app_main(){
    ESP_LOGI("rusEFI-runtime","Native runtime foundation: actual upstream configuration, no physical I/O");
    ESP_LOGI("rusEFI-runtime","CONFIG ABI | engine=%u | persistent=%u | container=%u",unsigned(sizeof(engine_configuration_s)),unsigned(sizeof(persistent_config_s)),unsigned(sizeof(persistent_config_container_s)));
    ESP_LOGI("rusEFI-runtime","TUNE ABI CRC PASS | assertions=%u",runTuneAbiChecks());
    ESP_LOGI("rusEFI-runtime","SENSOR REGISTRY PASS | assertions=%u",runSensorRegistryChecks());
    ESP_LOGI("rusEFI-runtime","PAGE4 ABI CRC PASS | bytes=%u | assertions=%u",unsigned(sizeof(page4_s)),runPage4AbiChecks());
    ESP_LOGI("rusEFI-runtime","MODULE CHECKS PASS | assertions=%u",runModuleChecks());
    ESP_LOGI("rusEFI-runtime","RUNTIME FOUNDATION PASS | engine controller not yet integrated");
}
