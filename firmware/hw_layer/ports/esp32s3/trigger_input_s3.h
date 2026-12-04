#pragma once
#include "driver/gpio.h"
#include "trigger_edge_queue.h"
namespace rusefi_esp32s3 {
// Experimental conditioned logic-level trigger input, timestamped in GPIO ISR.
// Not a hardware edge-latch, VR interface, or production trigger controller.
// Sole owner of GPIO ISR service; start/stop/read from engine core 1 only.
// No auto-attachment, pin defaults, output activation, or cache-disabled ISR.
class TriggerInput {
public:
    TriggerInput()=default;
    TriggerInput(const TriggerInput&)=delete;
    TriggerInput& operator=(const TriggerInput&)=delete;
    esp_err_t start(int crank,int cam,bool risingOnly=true);
    esp_err_t stop();
    bool read(TriggerEdge& edge);
    bool fault()const;
    unsigned peak()const;
private:
    struct Context{TriggerInput* self=nullptr;gpio_num_t pin=GPIO_NUM_NC;uint8_t index=0;};
    static void onEdge(void* arg);
    TriggerEdgeQueue<128> queue_;
    Context inputs_[2]{};
    bool serviceOwned_=false,active_=false,added_[2]{};
    bool risingOnly_=true;
};
}
