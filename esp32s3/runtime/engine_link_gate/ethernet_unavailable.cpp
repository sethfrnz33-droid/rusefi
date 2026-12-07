// No-I/O Engine construction gate ONLY. The original Ethernet source remains
// a required application input; do not link this guard alongside that source.
#if !defined(RUSEFI_ALL_MODULE_COMPILE_ONLY) || EFI_TUNER_STUDIO || !EFI_ETHERNET
#error "This guard is only for the no-I/O Engine construction gate"
#endif
#include <cstdlib>
#include "esp_log.h"
void EthernetConsoleModule::initNoConfiguration() {
    ESP_LOGE("engine-link", "Ethernet/TunerStudio integration unavailable; refusing module startup");
    std::abort();
}
