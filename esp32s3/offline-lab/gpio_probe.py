#!/usr/bin/env python3
"""Generate the separately built, emulator-only GPIO loopback probe.
Do not flash the resulting image to physical hardware: virtual pins 4/5
are fixture assignments, not the ECU PCB pinout. The default bench is unchanged.
"""
import argparse
from pathlib import Path

PROBE = '''
    // Local virtual-only fixture. Never flash this experimental image to hardware.
    {
        using namespace rusefi_esp32s3;
        TriggerInput input;
        constexpr gpio_num_t pins[]={GPIO_NUM_4,GPIO_NUM_5};
        ESP_ERROR_CHECK(input.start(pins[0],pins[1],false));
        for(auto pin:pins){ESP_ERROR_CHECK(gpio_set_level(pin,0));ESP_ERROR_CHECK(gpio_set_direction(pin,GPIO_MODE_INPUT_OUTPUT));}
        vTaskDelay(2);
        TriggerEdge edge{};
        while(input.read(edge)){}
        unsigned count=0;
        uint64_t last=0;
        for(unsigned n=0;n<64;n++){
            unsigned index=n%2;
            bool level=(n/2)%2==0;
            ESP_ERROR_CHECK(gpio_set_level(pins[index],level));
            auto start=esp_timer_get_time();
            while(!input.read(edge)&&esp_timer_get_time()-start<100000)vTaskDelay(1);
            if(edge.input!=index||edge.rising!=level||edge.ticks<=last||input.fault()){
                ESP_LOGE("rusEFI","VIRTUAL GPIO FAIL | step=%u | channel=%u | rising=%u | tick=%llu",n,unsigned(edge.input),unsigned(edge.rising),(unsigned long long)edge.ticks);
                std::abort();
            }
            last=edge.ticks;++count;
        }
        ESP_ERROR_CHECK(input.stop());
        for(auto pin:pins)ESP_ERROR_CHECK(gpio_reset_pin(pin));
        ESP_LOGI("rusEFI","VIRTUAL GPIO PASS | edges=%u | both inputs | real GPIO ISR path",count);
    }
'''

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('source', type=Path)
    ap.add_argument('output', type=Path)
    args = ap.parse_args()
    if args.source.resolve() == args.output.resolve() or args.output.exists():
        ap.error('Output must be a new file in a separate emulator lab copy')
    src = args.source.read_text()
    include = '#include <new>'
    anchor = '    usePhysicalSchedulerClock();\n'
    if src.count(include) != 1 or src.count(anchor) != 1 or 'VIRTUAL GPIO PASS' in src:
        ap.error('Expected an unmodified compatible bench main.cpp')
    src = src.replace(include, include+'\n#include "trigger_input_s3.h"')
    src = src.replace(anchor, anchor+PROBE.lstrip('\n'))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open('x') as f:
        f.write(src)
    print('EMULATOR ONLY; never flash this probe to hardware')

if __name__ == '__main__':
    main()
