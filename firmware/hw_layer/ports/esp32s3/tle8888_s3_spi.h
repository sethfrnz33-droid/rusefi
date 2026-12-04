#pragma once
#include "driver/spi_master.h"
#include "tle8888_s3_protocol.h"
#include "tle8888_s3_management.h"
namespace tle8888_s3 {
// Caller supplies an already initialized SPI bus and explicit PCB CS pins.
// Single task owner; no ISR use. Keep INJEN and IGNEN hardware-inhibited.
class DualSpi {
public:
    DualSpi()=default;
    DualSpi(const DualSpi&)=delete;
    DualSpi& operator=(const DualSpi&)=delete;
    esp_err_t attach(spi_host_device_t host,int csA,int csB);
    esp_err_t detach();
    esp_err_t read(unsigned chip,Diagnostics& out);
    // Requires hardware inhibit and a single owning task; no automatic enable.
    esp_err_t initializeInhibited(unsigned chip);
    esp_err_t serviceInhibited(unsigned chip);
    esp_err_t watchdogStatus(unsigned chip,WatchdogStatus& out);
    uint64_t nextWindowUs(unsigned chip) const;
private:
    struct Exchange {DualSpi* owner;unsigned chip;bool operator()(uint16_t tx,uint16_t& rx){return owner->exchange(chip,tx,rx)==ESP_OK;}};
    struct Clock {uint64_t operator()()const;};
    InhibitedManager<Exchange,Clock> managers_[2]{};
    spi_device_handle_t chips_[2]{};
    esp_err_t exchange(unsigned chip,uint16_t tx,uint16_t& rx);
};
}
