// Offline original startup boundary test. Not an ECU board implementation.
#if !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY) || EFI_PROD_CODE || (EFI_TUNER_STUDIO && !defined(RUSEFI_NATIVE_TS_AUDIT))
#error "Offline startup boundary only"
#endif
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "board_overrides.h"
#include "../../../firmware/rusefi.h"
#include <cstdlib>

// This deliberately describes a board with no attached peripherals. It does
// not install a physical pin map or fake any hardware service.
static void validateFixtureBoard() {
    if (xPortGetCoreID() != 1 || xPortInIsrContext()) std::abort();
    ESP_LOGI("startup-gate", "OFFLINE BOARD CALLBACK | no physical mapping");
}
void setup_custom_board_overrides() {
    custom_board_preHalInit = validateFixtureBoard;
}
void baseMCUInit() {
    // IDF has already initialized the MCU before app_main. Verify that the
    // original startup is in the intended task and has a monotonic clock.
    if (xPortGetCoreID() != 1 || xPortInIsrContext() || esp_timer_get_time() <= 0) std::abort();
    ESP_LOGI("startup-gate", "MCU FOUNDATION READY | IDF initialized");
}
void nativeLogCommandReboot() {
    // No persistent first-fault record exists in this fixture: refuse instead
    // of masking a previous fault with a commanded reboot.
    ESP_LOGE("startup-gate", "REBOOT RECORD UNAVAILABLE | refusing reboot");
    std::abort();
}
extern "C" [[noreturn]] void rebootNow() {
    ESP_LOGE("startup-gate", "REBOOT UNAVAILABLE | refusing reboot");
    std::abort();
}
void enableOfflineSchedulerTaskDispatch();
static void startupTask(void*) {
    enableOfflineSchedulerTaskDispatch();
    ESP_LOGI("startup-gate", "ORIGINAL STARTUP ENTER");
    runNativeRusEfiStartup();
}
#if defined(RUSEFI_NATIVE_TS_AUDIT)
void startNativeTsLoopbackRegression();
#endif
extern "C" void app_main() {
    if (xTaskCreatePinnedToCore(startupTask, "startup_gate", 8192, nullptr, 5, nullptr, 1) != pdPASS) std::abort();
#if defined(RUSEFI_NATIVE_TS_AUDIT)
    startNativeTsLoopbackRegression();
#endif
}
