#include "native_nvs_storage.h"
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <iostream>
using S = StorageStatus;
using rusefi_esp32s3::NativeNvsStorage;
static bool permitted=false, opened=false, rw=false;
static int initResult=ESP_OK, openResult=ESP_OK, setResult=ESP_OK, commitResult=ESP_OK, getResult=ESP_OK;
static unsigned writes=0, commits=0, closes=0, opens=0;
static std::map<std::string,std::vector<uint8_t>> records, staged;
static bool permit(){return permitted;}
esp_err_t nvs_flash_init_partition(const char* p){assert(!strcmp(p,"rusefi_cfg"));return initResult;}
esp_err_t nvs_open_from_partition(const char* p,const char* ns,nvs_open_mode_t m,nvs_handle_t* h){
    assert(!strcmp(p,"rusefi_cfg")&&!strcmp(ns,"settings")&&!opened);++opens;
    if(openResult!=ESP_OK)return openResult;
    opened=true;rw=m==NVS_READWRITE;*h=1;return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h,const char* k,const void* p,size_t n){
    assert(h==1&&opened&&rw);++writes;if(setResult!=ESP_OK)return setResult;
    const auto* b=static_cast<const uint8_t*>(p);staged[k]={b,b+n};return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h,const char* k,void* p,size_t* n){
    assert(h==1&&opened&&!rw);if(getResult!=ESP_OK)return getResult;
    auto i=records.find(k);if(i==records.end())return ESP_ERR_NVS_NOT_FOUND;
    if(p&&*n<i->second.size())return ESP_ERR_NVS_INVALID_LENGTH;
    *n=i->second.size();if(p)memcpy(p,i->second.data(),*n);return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h){assert(h==1&&opened&&rw);++commits;if(commitResult!=ESP_OK)return commitResult;for(auto& [k,v]:staged)records[k]=v;return ESP_OK;}
void nvs_close(nvs_handle_t h){assert(h==1&&opened);opened=false;staged.clear();++closes;}
int main(){
    NativeNvsStorage s(permit);uint8_t b[8]={1,2,3,4,5,6,7,8}, out[8]{};
    assert(s.read(1,out,8)==S::NotAvailable&&s.store(1,b,8)==S::NotAvailable);
    initResult=ESP_FAIL;assert(s.init()==ESP_FAIL&&!s.isReady());
    initResult=ESP_OK;assert(s.init()==ESP_OK&&s.isReady());
    assert(!s.isIdSupported(0)&&!s.isIdSupported(8));
    assert(s.store(0,b,8)==S::NotSupported&&s.read(8,out,8)==S::NotSupported);
    assert(s.read(1,out,8)==S::NotFound&&s.store(1,b,8)==S::NotAvailable&&writes==0);
    permitted=true;
    assert(s.store(1,nullptr,8)==S::Failed&&s.store(1,b,0)==S::Failed&&s.read(1,nullptr,8)==S::Failed);
    for(unsigned id=1;id<8;++id){b[0]=id;assert(s.isIdSupported(id)&&s.store(id,b,8)==S::Ok);}
    for(unsigned id=1;id<8;++id){assert(s.read(id,out,8)==S::Ok&&out[0]==id);}
    memset(out,0xAA,8);assert(s.read(1,out,7)==S::IncompatibleVersion&&out[0]==0xAA);
    unsigned count=commits;setResult=ESP_FAIL;assert(s.store(1,b,8)==S::Failed&&commits==count);setResult=ESP_OK;
    commitResult=ESP_FAIL;assert(s.store(1,b,8)==S::Failed);commitResult=ESP_OK;
    assert(s.read(1,out,8)==S::Ok&&out[0]==1);
    getResult=ESP_ERR_NVS_TYPE_MISMATCH;assert(s.read(1,out,8)==S::IncompatibleVersion);getResult=ESP_OK;
    openResult=ESP_ERR_NVS_NOT_FOUND;assert(s.read(1,out,8)==S::NotFound);openResult=ESP_FAIL;assert(s.store(1,b,8)==S::Failed);openResult=ESP_OK;
    NativeNvsStorage reboot(permit);assert(reboot.init()==ESP_OK&&reboot.read(2,out,8)==S::Ok&&out[0]==2);
    NativeNvsStorage denied(nullptr);assert(denied.init()==ESP_OK&&denied.store(1,b,8)==S::NotAvailable);
    assert(s.format()==S::NotSupported&&records.size()==7&&!opened&&opens==closes+2);
    std::cout<<"NVS ADAPTER HOST PASS | all 7 records, failure propagation, no erase, reopen and length checks\n";
}
