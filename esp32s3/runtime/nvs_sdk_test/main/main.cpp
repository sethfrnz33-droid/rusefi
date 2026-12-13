#include "native_nvs_storage.h"
#include "esp_system.h"
#include "esp_log.h"
#include <cstring>
#include <cstdlib>
#include <cstdio>
using rusefi_esp32s3::NativeNvsStorage;
using S=StorageStatus;
static bool allowed=false;
static bool permit(){return allowed;}
static uint8_t data[65536], readback[65536];
static void check(bool ok, const char* msg){if(!ok){printf("NVS FAIL: %s\n",msg);abort();}}
static constexpr size_t sizes[]={0,65536,65536,8192,16384,8192,4096,4096};
static void fill(unsigned id,unsigned revision){for(size_t i=0;i<sizes[id];++i)data[i]=uint8_t(i*31u+id*17u+revision);}
extern "C" void app_main(){
    NativeNvsStorage s(permit);
    check(s.init()==ESP_OK,"init");
    auto state=s.read(1,readback,sizes[1]);
    if(state==S::NotFound){
        check(s.store(1,data,sizes[1])==S::NotAvailable,"permission denied");
        allowed=true;
        for(unsigned rev=0;rev<3;++rev)for(unsigned id=1;id<8;++id){
            fill(id,rev);check(s.store(id,data,sizes[id])==S::Ok,"store");
            check(s.read(id,readback,sizes[id])==S::Ok&&!memcmp(data,readback,sizes[id]),"verify");
        }
        check(s.format()==S::NotSupported,"no erase");
        puts("NVS WRITE PASS | 21 record writes; rebooting");fflush(stdout);esp_restart();
    }
    check(state==S::Ok,"primary read after reboot");
    for(unsigned id=1;id<8;++id){fill(id,2);check(s.read(id,readback,sizes[id])==S::Ok&&!memcmp(data,readback,sizes[id]),"reboot read");}
    check(s.read(1,readback,sizes[1]-1)==S::IncompatibleVersion,"wrong length");
    puts("NVS REAL SDK REBOOT PASS | all 7 records");fflush(stdout);
}
