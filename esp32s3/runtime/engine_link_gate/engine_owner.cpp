// Emulator-only executable link gate; never use this incomplete image on a vehicle.
#ifndef RUSEFI_ALL_MODULE_COMPILE_ONLY
#error "Audit-only Engine owner"
#endif
#include "esp_log.h"
Engine ___engine;
extern "C" void app_main() {
    ESP_LOGI("engine-link", "ENGINE CONSTRUCTED | bytes=%u", unsigned(sizeof(Engine)));
    // No actuator or board initialization. Original engine reference setup only.
    engine->setConfig();
    ESP_LOGI("engine-link", "ENGINE CONFIG INITIALIZED");
}
