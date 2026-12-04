#pragma once
#include "driver/spi_master.h"
#include "tle8888_s3_protocol.h"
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
private:
    spi_device_handle_t chips_[2]{};
    esp_err_t exchange(unsigned chip,uint16_t tx,uint16_t& rx);
};
}
