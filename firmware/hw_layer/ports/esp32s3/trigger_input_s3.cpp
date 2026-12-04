#include "trigger_input_s3.h"
#include "scheduler_clock.h"
#include "scheduler_lock.h"
#include "esp_intr_alloc.h"
namespace rusefi_esp32s3 {
esp_err_t TriggerInput::start(int crank,int cam,bool risingOnly){
    if(xPortGetCoreID()!=1||serviceOwned_||!esp32s3SchedulerClockReady())return ESP_ERR_INVALID_STATE;
    if(crank<0||cam<0||crank>=GPIO_NUM_MAX||cam>=GPIO_NUM_MAX||crank==cam||
        !GPIO_IS_VALID_GPIO(crank)||!GPIO_IS_VALID_GPIO(cam))return ESP_ERR_INVALID_ARG;
    auto err=gpio_install_isr_service(ESP_INTR_FLAG_LEVEL1);
    if(err!=ESP_OK)return err; // do not take over another subsystem's service
    serviceOwned_=true;
    inputs_[0]={this,static_cast<gpio_num_t>(crank),0};
    inputs_[1]={this,static_cast<gpio_num_t>(cam),1};
    risingOnly_=risingOnly;
    queue_.reset();
    gpio_config_t cfg{};
    cfg.pin_bit_mask=(1ULL<<crank)|(1ULL<<cam);
    cfg.mode=GPIO_MODE_INPUT;
    cfg.pull_up_en=GPIO_PULLUP_DISABLE;cfg.pull_down_en=GPIO_PULLDOWN_DISABLE;
    cfg.intr_type=GPIO_INTR_DISABLE;
    err=gpio_config(&cfg);
    if(err!=ESP_OK){stop();return err;}
    for(unsigned i=0;i<2;i++){
        err=gpio_isr_handler_add(inputs_[i].pin,onEdge,&inputs_[i]);
        if(err!=ESP_OK){stop();return err;}
        added_[i]=true;
        err=gpio_intr_disable(inputs_[i].pin);
        if(err!=ESP_OK){stop();return err;}
        err=gpio_set_intr_type(inputs_[i].pin,risingOnly?GPIO_INTR_POSEDGE:GPIO_INTR_ANYEDGE);
        if(err!=ESP_OK){stop();return err;}
    }
    {chibios_rt::CriticalSectionLocker guard;active_=true;}
    for(auto& input:inputs_){
        err=gpio_intr_enable(input.pin);
        if(err!=ESP_OK){stop();return err;}
    }
    return ESP_OK;
}
esp_err_t TriggerInput::stop(){
    if(xPortGetCoreID()!=1)return ESP_ERR_INVALID_STATE;
    if(!serviceOwned_)return ESP_OK;
    {chibios_rt::CriticalSectionLocker guard;active_=false;}
    esp_err_t first=ESP_OK;
    for(unsigned i=0;i<2;i++){
        if(added_[i]){
            const auto a=gpio_intr_disable(inputs_[i].pin);
            const auto b=gpio_isr_handler_remove(inputs_[i].pin);
            if(first==ESP_OK&&a!=ESP_OK)first=a;
            if(first==ESP_OK&&b!=ESP_OK)first=b;
            added_[i]=false;
        }
    }
    gpio_uninstall_isr_service();
    serviceOwned_=false;
    return first;
}
void TriggerInput::onEdge(void* arg){
    auto& ctx=*static_cast<Context*>(arg);
    auto& self=*ctx.self;
    // Timestamp at software ISR entry, not at the electrical transition.
    const auto now=esp32s3SchedulerTicks();
    const bool rising=self.risingOnly_||gpio_get_level(ctx.pin)!=0;
    chibios_rt::CriticalSectionLocker guard;
    if(self.active_)self.queue_.push({now,ctx.index,rising});
}
bool TriggerInput::read(TriggerEdge& edge){
    if(xPortGetCoreID()!=1)return false;
    chibios_rt::CriticalSectionLocker guard;
    return active_&&queue_.pop(edge);
}
bool TriggerInput::fault()const{
    chibios_rt::CriticalSectionLocker guard;return queue_.fault();
}
unsigned TriggerInput::peak()const{
    chibios_rt::CriticalSectionLocker guard;return queue_.peak();
}
}
