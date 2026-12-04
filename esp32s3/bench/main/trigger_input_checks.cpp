#include "trigger_edge_queue.h"
#include "trigger_input_s3.h"
#include <cstdlib>
unsigned runTriggerInputQueueChecks(){
    using namespace rusefi_esp32s3;
    unsigned checks=0;
    auto check=[&](bool ok){++checks;if(!ok)std::abort();};
    TriggerEdgeQueue<128> queue;
    TriggerEdge e{};
    check(!queue.pop(e));
    for(unsigned k=0;k<32;k++){
        for(unsigned i=0;i<128;i++)check(queue.push({uint64_t(k)*128+i,i%2?uint8_t(1):uint8_t(0),bool(i%3)}));
        check(queue.size()==128&&queue.peak()==128);
        for(unsigned i=0;i<128;i++){
            check(queue.pop(e));
            check(e.ticks==uint64_t(k)*128+i&&e.input==i%2&&e.rising==bool(i%3));
        }
        check(!queue.pop(e)&&queue.size()==0);
    }
    queue.reset();
    for(unsigned i=0;i<128;i++)check(queue.push({i,0,true}));
    check(!queue.push({128,1,true})&&queue.fault());
    check(!queue.pop(e)&&!queue.push({129,0,true}));
    queue.reset();
    check(queue.push({10,0,true}));
    check(queue.push({10,1,true}));
    check(!queue.push({9,0,true})&&queue.fault()&&!queue.pop(e));
    queue.reset();
    check(!queue.push({0,2,true})&&queue.fault());
    queue.reset();
    check(!queue.fault()&&queue.size()==0&&queue.peak()==0);
    // Link actual driver and verify pre-init rejection without touching any pin.
    TriggerInput driver;
    check(driver.start(-1,-1)==ESP_ERR_INVALID_STATE);
    check(driver.stop()==ESP_OK&&!driver.fault()&&driver.peak()==0);
    return checks;
}
