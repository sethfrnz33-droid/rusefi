// Explicit offline construction-fixture boundary; never link on a vehicle.
#ifndef RUSEFI_ALL_MODULE_COMPILE_ONLY
#error "Audit-only CAN board refusal"
#endif
#include "native_can_lifecycle.h"
#include "esp_log.h"
#include <cstdlib>

bool nativeCanBoardPins(NativeCanBoardPins&) {
    // No logical/physical mapping and no transceiver available in this fixture.
    return false;
}
void nativeCanStopChangedPins() {
    ESP_LOGE("engine-link", "CAN pin ownership unavailable; refusing configuration change");
    std::abort();
}
void nativeCanStartChangedPins() {
    ESP_LOGE("engine-link", "CAN pin ownership unavailable; refusing configuration change");
    std::abort();
}
