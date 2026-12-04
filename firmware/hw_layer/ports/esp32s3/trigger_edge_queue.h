#pragma once
#include <cstdint>
// Caller owns serialization. On any lost or nonmonotonic timestamp, stop
// accepting events until explicitly reset: downstream phase is no longer trustworthy.
namespace rusefi_esp32s3 {
struct TriggerEdge { uint64_t ticks=0; uint8_t input=0; bool rising=false; };
template<unsigned Capacity> class TriggerEdgeQueue {
    static_assert(Capacity>0);
public:
    bool push(TriggerEdge e){
        if(fault_)return false;
        if(e.input>1||count_==Capacity||(seen_&&e.ticks<last_)){fault_=true;return false;}
        data_[write_]=e;write_=(write_+1)%Capacity;++count_;
        if(count_>peak_)peak_=count_;
        seen_=true;last_=e.ticks;
        return true;
    }
    bool pop(TriggerEdge& e){
        if(fault_||!count_)return false;
        e=data_[read_];read_=(read_+1)%Capacity;--count_;return true;
    }
    bool fault()const{return fault_;}
    unsigned size()const{return count_;}
    unsigned peak()const{return peak_;}
    void reset(){read_=write_=count_=peak_=0;last_=0;seen_=fault_=false;}
private:
    TriggerEdge data_[Capacity]{};
    unsigned read_=0,write_=0,count_=0,peak_=0;
    uint64_t last_=0;
    bool seen_=false,fault_=false;
};
}
