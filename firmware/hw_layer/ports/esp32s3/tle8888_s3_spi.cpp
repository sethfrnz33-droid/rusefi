#include "tle8888_s3_spi.h"
#include "driver/gpio.h"
#include "esp_timer.h"
namespace tle8888_s3 {
esp_err_t DualSpi::attach(spi_host_device_t host,int csA,int csB){
    if(chips_[0]||chips_[1])return ESP_ERR_INVALID_STATE;
    if(csA<0||csB<0||csA==csB||!GPIO_IS_VALID_OUTPUT_GPIO(csA)||!GPIO_IS_VALID_OUTPUT_GPIO(csB))return ESP_ERR_INVALID_ARG;
    const int cs[]={csA,csB};
    for(unsigned i=0;i<2;i++){
        spi_device_interface_config_t cfg{};
        cfg.mode=1; // idle low, sample falling edge, shift rising
        cfg.clock_speed_hz=1000000; // conservative initial bench rate
        cfg.spics_io_num=cs[i];cfg.queue_size=1;
        cfg.flags=SPI_DEVICE_BIT_LSBFIRST;
        cfg.cs_ena_posttrans=2;
        const auto result=spi_bus_add_device(host,&cfg,&chips_[i]);
        if(result!=ESP_OK){detach();return result;}
    }
    return ESP_OK;
}
esp_err_t DualSpi::detach(){
    for(auto& m:managers_)m={};
    esp_err_t result=ESP_OK;
    for(auto& chip:chips_){
        if(chip){const auto e=spi_bus_remove_device(chip);if(e==ESP_OK)chip=nullptr;else result=e;}
    }
    return result;
}
esp_err_t DualSpi::exchange(unsigned chip,uint16_t tx,uint16_t& rx){
    if(chip>=2||!chips_[chip])return ESP_ERR_INVALID_STATE;
    spi_transaction_t t{};
    t.length=16;t.flags=SPI_TRANS_USE_TXDATA|SPI_TRANS_USE_RXDATA;
    t.tx_data[0]=uint8_t(tx);t.tx_data[1]=uint8_t(tx>>8);
    const auto e=spi_device_polling_transmit(chips_[chip],&t);
    if(e==ESP_OK)rx=uint16_t(t.rx_data[0])|(uint16_t(t.rx_data[1])<<8);
    return e;
}
esp_err_t DualSpi::read(unsigned chip,Diagnostics& out){
    if(chip>=2||!chips_[chip])return ESP_ERR_INVALID_STATE;
    esp_err_t error=ESP_OK;
    const bool ok=readDiagnostics([&](uint16_t tx,uint16_t& rx){
        error=exchange(chip,tx,rx);return error==ESP_OK;
    },out);
    return ok?ESP_OK:(error!=ESP_OK?error:ESP_ERR_INVALID_RESPONSE);
}
uint64_t DualSpi::Clock::operator()()const{return uint64_t(esp_timer_get_time());}
esp_err_t DualSpi::initializeInhibited(unsigned chip){
    if(chip>=2||!chips_[chip])return ESP_ERR_INVALID_STATE;
    Exchange x{this,chip};Clock clock;
    return managers_[chip].initialize(x,clock)?ESP_OK:ESP_FAIL;
}
esp_err_t DualSpi::serviceInhibited(unsigned chip){
    if(chip>=2||!chips_[chip])return ESP_ERR_INVALID_STATE;
    Exchange x{this,chip};Clock clock;
    return managers_[chip].service(x,clock)?ESP_OK:ESP_FAIL;
}
esp_err_t DualSpi::watchdogStatus(unsigned chip,WatchdogStatus& out){
    if(chip>=2||!chips_[chip])return ESP_ERR_INVALID_STATE;
    Exchange x{this,chip};
    return managers_[chip].status(x,out)?ESP_OK:ESP_FAIL;
}
uint64_t DualSpi::nextWindowUs(unsigned chip)const{
    return chip<2&&managers_[chip].initialized()?managers_[chip].nextWindowUs():0;
}
}
