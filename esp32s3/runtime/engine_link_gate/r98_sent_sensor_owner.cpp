// Offline SENT sensor-registry regression. Never flash to a vehicle.
#if !defined(RUSEFI_NATIVE_SENT_SENSOR_AUDIT) || !defined(RUSEFI_NATIVE_STORAGE_AUDIT) || EFI_PROD_CODE
#error "Offline SENT sensor audit only"
#endif
#define baseMCUInit baseFixtureMCUInit
#define setup_custom_board_overrides setupFixtureBoardOverrides
#define startNativeTsLoopbackRegression startSentSensorRegression
#include "r75_startup_owner.cpp"
#undef baseMCUInit
#undef setup_custom_board_overrides
#undef startNativeTsLoopbackRegression
#include "native_nvs_storage.h"
#include "native_startup_audit.h"
#include "native_sent_sensor_audit.h"
#include <cmath>
namespace {
using rusefi::esp32s3::NativeSentSnapshot;
bool denyWrite(){return false;}
rusefi_esp32s3::NativeNvsStorage backend(denyWrite);
void configure(){
    engineConfiguration->consumeObdSensors=false;
    engineConfiguration->sentEtbType=SentEtbType::FORD_TYPE_1;
    engineConfiguration->EtbSentInput=SentInput::INPUT1;
    engineConfiguration->FuelHighPressureSentType=SentFuelHighPressureType::GM_TYPE;
    engineConfiguration->FuelHighPressureSentInput=SentInput::INPUT2;
}
void check(bool ok,const char* why){if(!ok){ESP_LOGE("sent-sensor","FAIL: %s",why);std::abort();}}
void task(void*){
    namespace audit=rusefi::esp32s3::startup_audit;
    while(!audit::configInitialized.load(std::memory_order_acquire)||!audit::main.load())vTaskDelay(1);
    check(engine->rpmCalculator.isStopped(),"stopped");
    check(Sensor::hasSensor(SensorType::Tps1Unfiltered)&&Sensor::hasSensor(SensorType::FuelPressureHigh),"original registrations");
    NativeSentSnapshot tps{500000}, pressure{500000};
    const auto now=uint64_t(getTimeNowUs());
    check(now>0,"clock established");
    check(tps.publish({0,1905,0,now},now),"TPS sample");
    check(pressure.publish({0,283,283,now},now),"pressure sample");
    nativeSentSensorAuditUpdate(SentInput::INPUT1,tps);
    nativeSentSensorAuditUpdate(SentInput::INPUT2,pressure);
    auto a=Sensor::get(SensorType::Tps1Unfiltered), b=Sensor::get(SensorType::FuelPressureHigh);
    check(a&&std::abs(a.Value-50)<0.01f,"original Ford TPS conversion");
    check(b&&std::abs(b.Value-1000)<0.01f,"original pressure conversion");
    tps.invalidate();nativeSentSensorAuditUpdate(SentInput::INPUT1,tps);
    check(!Sensor::get(SensorType::Tps1Unfiltered),"TPS invalidation");
    check(bool(Sensor::get(SensorType::FuelPressureHigh)),"pressure independent");
    const auto later=uint64_t(getTimeNowUs());
    check(later>now,"monotonic clock");
    check(tps.publish({0,250,0,later},later),"TPS recovery");
    nativeSentSensorAuditUpdate(SentInput::INPUT1,tps);
    a=Sensor::get(SensorType::Tps1Unfiltered);check(a&&std::abs(a.Value)<0.01f,"TPS recovered");
    vTaskDelay(pdMS_TO_TICKS(70));
    nativeSentSensorAuditUpdate(SentInput::INPUT2,pressure);
    check(!Sensor::get(SensorType::FuelPressureHigh),"original pressure timeout not refreshed");
    check(bool(Sensor::get(SensorType::Tps1Unfiltered)),"TPS independent timeout");
    const auto fresh=uint64_t(getTimeNowUs());
    check(pressure.publish({0,200,200,fresh},fresh),"pressure recovery");
    nativeSentSensorAuditUpdate(SentInput::INPUT2,pressure);
    b=Sensor::get(SensorType::FuelPressureHigh);check(b&&std::abs(b.Value-100)<0.01f,"pressure recovered");
    pressure.invalidate();nativeSentSensorAuditUpdate(SentInput::INPUT2,pressure);
    check(!Sensor::get(SensorType::FuelPressureHigh),"pressure invalidation");
    vTaskDelay(pdMS_TO_TICKS(200));
    nativeSentSensorAuditUpdate(SentInput::INPUT1,tps);
    check(!Sensor::get(SensorType::Tps1Unfiltered),"original TPS timeout not refreshed");
    ESP_LOGI("sent-sensor","SENT SENSOR PASS | original registrations, conversions, capture timestamps, invalidation and recovery");
    fflush(stdout);vTaskDelete(nullptr);
}
}
void setup_custom_board_overrides(){setupFixtureBoardOverrides();custom_board_ConfigOverrides=configure;}
void baseMCUInit(){baseFixtureMCUInit();ESP_ERROR_CHECK(backend.init());check(storageRegisterStorage(STORAGE_INT_FLASH,&backend),"backend register");}
void startSentSensorRegression(){check(xTaskCreatePinnedToCore(task,"sent_sensor",8192,nullptr,3,nullptr,1)==pdPASS,"task");}
