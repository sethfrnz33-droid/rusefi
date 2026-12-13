// Offline MAP averaging sample regression; never flash.
#if !EFI_MAP_AVERAGING || !defined(MODULE_MAP_AVERAGING) || !defined(RUSEFI_NATIVE_STORAGE_AUDIT) || EFI_PROD_CODE
#error "Offline MAP averaging audit only"
#endif
#define baseMCUInit baseFixtureMCUInit
#define startNativeTsLoopbackRegression startMapRegression
#include "r75_startup_owner.cpp"
#undef baseMCUInit
#undef startNativeTsLoopbackRegression
#include "native_nvs_storage.h"
#include "native_startup_audit.h"
#include "map_averaging.h"
#include "linear_func.h"
#include <cmath>
namespace {
bool denyWrite(){return false;}
rusefi_esp32s3::NativeNvsStorage backend(denyWrite);
void check(bool ok,const char* why){if(!ok){ESP_LOGE("map-audit","FAIL: %s",why);std::abort();}}
void task(void*) {
    namespace audit=rusefi::esp32s3::startup_audit;
    while(!audit::configInitialized.load(std::memory_order_acquire)||!audit::main.load())vTaskDelay(1);
    check(engine->rpmCalculator.isStopped(),"stopped");
    // Initialize the original running-minimum buffer using the original module callback.
    engine->module<MapAveragingModule>()->onConfigurationChange(nullptr);
    LinearFunc converter;
    converter.configure(0,0,5,200,10,190);
    MapAverager sensor(SensorType::MapFast,MS2NT(200));
    sensor.setFunction(converter);
    check(!sensor.get(),"initially invalid");
    sensor.onAdcSample(2,false);
    check(!engine->outputChannels.isMapValid,"unready channel");
    sensor.start(0);
    sensor.onAdcSample(1,true);
    check(engine->outputChannels.isMapValid,"ready channel");
    sensor.onAdcSample(2,true);
    sensor.onAdcSample(3,true);
    check(!sensor.submit(0),"exclude invalid low sample");
    check(!sensor.submit(5),"exclude invalid high sample");
    sensor.stop();
    check(sensor.get() && std::abs(sensor.get().Value-80)<0.01f,"original average 80 kPa");
    check(engine->outputChannels.mapPerCylinder[0]==80,"per cylinder telemetry");
    check(bool(sensor.submit(4)),"outside-window conversion");
    sensor.start(0);
    check(bool(sensor.submit(2)),"valid second window");
    sensor.stop();
    check(sensor.get() && std::abs(sensor.get().Value-80)<0.01f,"window reset");
    sensor.start(0); sensor.stop();
    check(sensor.get() && std::abs(sensor.get().Value-80)<0.01f,"empty window retains last reading");
    vTaskDelay(pdMS_TO_TICKS(250));
    check(!sensor.get(),"stale sensor times out");
    ESP_LOGI("map-audit","MAP SAMPLE PASS | original conversion, window average 80 kPa, invalid exclusion, empty window, stale timeout");
    fflush(stdout);vTaskDelete(nullptr);
}
}
void baseMCUInit(){baseFixtureMCUInit();ESP_ERROR_CHECK(backend.init());check(storageRegisterStorage(STORAGE_INT_FLASH,&backend),"backend register");}
void startMapRegression(){check(xTaskCreatePinnedToCore(task,"map_regression",8192,nullptr,3,nullptr,1)==pdPASS,"task");}
