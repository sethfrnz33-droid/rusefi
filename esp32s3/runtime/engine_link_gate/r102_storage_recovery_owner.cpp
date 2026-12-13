// Offline full engine storage test. Never flash a vehicle.
#if !defined(RUSEFI_NATIVE_STORAGE_AUDIT) || EFI_PROD_CODE
#error "Offline storage test only"
#endif
#define baseMCUInit baseFixtureMCUInit
#define setup_custom_board_overrides setupFixtureBoardOverrides
#define startNativeTsLoopbackRegression startStorageRegression
#include "r75_startup_owner.cpp"
#undef baseMCUInit
#undef setup_custom_board_overrides
#undef startNativeTsLoopbackRegression
#include "native_nvs_storage.h"
#include "native_startup_audit.h"
#include "engine_controller.h"
#include "persistent_configuration.h"
#include "second_tables.h"
#include "lua_config_page.h"
#include "esp_heap_caps.h"
#include <atomic>
#include <cstring>
namespace {
std::atomic<bool> permit{false};
bool allow(){return permit.load(std::memory_order_acquire);}
bool backendAllow(){return allow() && engine->rpmCalculator.isStopped();}
rusefi_esp32s3::NativeNvsStorage backend(backendAllow);
constexpr char marker[]="R102 recovery test";
void check(bool ok,const char* why){if(!ok){ESP_LOGE("storage-audit","FAIL: %s",why);std::abort();}}
void queue(StorageItemId id){TuneSaveMutexLocker lock(tuneSaveMutex);check(validateConfigForSave(),"original validation");check(storageRequestValidatedTuneWrite(id),"validated enqueue");}
void task(void*){
    using S=StorageStatus;
    namespace audit=rusefi::esp32s3::startup_audit;
    while(!audit::configInitialized.load(std::memory_order_acquire)||!audit::main.load())vTaskDelay(1);
    check(engine->rpmCalculator.isStopped(),"stopped");
    auto* saved=static_cast<persistent_config_container_s*>(heap_caps_calloc(1,sizeof(persistent_config_container_s),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
    check(saved,"readback buffer");
    const auto status=storageRead(EFI_SETTINGS_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved));
    ESP_LOGI("storage-audit","RECORD SIZES settings=%u tables=%u lua=%u",unsigned(sizeof(*saved)),unsigned(secondTablesGetStorageSize()),unsigned(luaConfigPageGetStorageSize()));
    if(status==S::NotFound){
        static_assert(sizeof(marker)<=sizeof(engineConfiguration->vehicleName));
        {TuneSaveMutexLocker lock(tuneSaveMutex);memset(engineConfiguration->vehicleName,0,sizeof(engineConfiguration->vehicleName));memcpy(engineConfiguration->vehicleName,marker,sizeof(marker));check(validateConfigForSave(),"valid marker tune");check(storageRequestValidatedTuneWrite(EFI_SETTINGS_RECORD_ID),"enqueue deferred");storageInvalidateValidatedTuneWrite(EFI_SETTINGS_RECORD_ID);}
        vTaskDelay(pdMS_TO_TICKS(250));check(storageIsBusy(),"deferred pending");
        check(storageRead(EFI_SETTINGS_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved))==S::NotFound,"no write while denied");
        permit.store(true,std::memory_order_release);check(storageWaitIdle(10000),"invalidated drain");
        check(storageRead(EFI_SETTINGS_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved))==S::NotFound,"invalidated tune not written");
        queue(EFI_SETTINGS_RECORD_ID);check(storageWaitIdle(10000),"settings burn idle");
        check(storageRead(EFI_SETTINGS_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved))==S::Ok&&saved->getCrc()==saved->crc,"primary CRC");
        check(!strcmp(saved->persistentConfiguration.engineConfiguration.vehicleName,marker),"primary marker");
        check(storageRead(EFI_SETTINGS_BACKUP_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved))==S::Ok&&saved->getCrc()==saved->crc,"backup CRC");
        queue(EFI_SECOND_TABLES_RECORD_ID);queue(EFI_LUA_PAGE_RECORD_ID);check(storageWaitIdle(10000),"extra pages burn idle");
        check(secondTablesIsValid()&&luaConfigPageIsValid(),"extra page CRCs");
        ESP_LOGI("storage-audit","STORAGE BURN PASS | denied, invalidated, primary, backup, tables, Lua");
        // Offline fault injection: corrupt only primary record CRC, not NVS metadata.
        check(storageRead(EFI_SETTINGS_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved))==S::Ok,"primary before fault");
        saved->crc ^= 1;
        check(backend.store(EFI_SETTINGS_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved))==S::Ok,"inject primary CRC fault");
        check(storageRead(EFI_SETTINGS_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved))==S::Ok&&saved->getCrc()!=saved->crc,"fault persisted");
        ESP_LOGI("storage-audit","PRIMARY CRC FAULT INJECTED");
        fflush(stdout);esp_restart();
    }
    check(status==S::Ok&&saved->getCrc()!=saved->crc,"primary still corrupt after reboot");
    check(!strcmp(engineConfiguration->vehicleName,marker),"original startup restored backup marker");
    check(storageRead(EFI_SETTINGS_BACKUP_RECORD_ID,reinterpret_cast<uint8_t*>(saved),sizeof(*saved))==S::Ok&&saved->getCrc()==saved->crc,"backup reboot CRC");
    check(secondTablesIsValid()&&luaConfigPageIsValid(),"original startup restored pages");
    heap_caps_free(saved);
    ESP_LOGI("storage-audit","STORAGE BACKUP RECOVERY PASS | original startup recovered valid backup");fflush(stdout);vTaskDelete(nullptr);
}
}
void setup_custom_board_overrides(){setupFixtureBoardOverrides();custom_board_allowFlashNow=allow;}
void baseMCUInit(){baseFixtureMCUInit();ESP_ERROR_CHECK(backend.init());check(storageRegisterStorage(STORAGE_INT_FLASH,&backend),"backend register");}
void startStorageRegression(){check(xTaskCreatePinnedToCore(task,"storage_regression",12288,nullptr,3,nullptr,1)==pdPASS,"fixture task");}
