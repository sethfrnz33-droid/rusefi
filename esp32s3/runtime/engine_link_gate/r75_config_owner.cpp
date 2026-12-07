// Isolated RAM-only original configuration stage; not continuous startup.
#if !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY) || EFI_PROD_CODE || EFI_TUNER_STUDIO || EFI_CONFIGURATION_STORAGE
#error "Offline configuration test only"
#endif
#include "esp_log.h"
#include "port_microsecond_timer.h"
#include "scheduler_clock.h"
#include "engine_controller.h"
#include "engine_configuration.h"
#include "extra_flash_pages.h"
#include "second_tables.h"
#include "lua_config_page.h"
#include <cstdlib>
#include <cstring>
void constructNativeEngine();
static void require(bool result) { if (!result) std::abort(); }
static void configTask(void*) {
    portInitMicrosecondTimer();
    require(esp32s3SchedulerClockReady());
    constructNativeEngine();
    engine->setConfig();
    initDataStructures();
    ESP_LOGI("config-gate", "ORIGINAL LOAD CONFIGURATION ENTER");
    loadConfiguration();
    loadExtraPages();
    require(engineConfiguration->engineType == DEFAULT_ENGINE_TYPE);
    require(engineConfiguration->injector.flow > 0);
    require(!engine->triggerCentral.triggerShape.shapeDefinitionError);
    require(!hasFirmwareError());
    auto* second = secondTablesGetState();
    require(std::memcmp(second->secondVeTable, config->veTable, sizeof(second->secondVeTable)) == 0);
    require(std::memcmp(second->secondIgnitionTable, config->ignitionTable, sizeof(second->secondIgnitionTable)) == 0);
    require(getExtraPageAddr(EFI_SECOND_TABLES_RECORD_ID) == secondTablesGetTsPage());
    require(getExtraPageSize(EFI_SECOND_TABLES_RECORD_ID) == sizeof(page4_s));
    require(getExtraPageAddr(EFI_LUA_PAGE_RECORD_ID) == luaConfigPageGetTsPage());
    require(getExtraPageSize(EFI_LUA_PAGE_RECORD_ID) == sizeof(page5_s));
    ESP_LOGI("config-gate", "ORIGINAL DEFAULTS AND EXTRA PAGES PASS");
    require(validateConfigOnStartUpOrBurn());
    require(!hasFirmwareError());
    ESP_LOGI("config-gate", "ORIGINAL CONFIG VALIDATION PASS | RAM only; no hardware/module startup");
    vTaskDelete(nullptr);
}
extern "C" void app_main() {
    if (xTaskCreatePinnedToCore(configTask, "config_gate", 8192, nullptr, 5, nullptr, 1) != pdPASS) std::abort();
}
