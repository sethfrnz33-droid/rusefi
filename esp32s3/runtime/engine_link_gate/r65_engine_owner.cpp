// Emulator-only executable link gate; never use this incomplete image on a vehicle.
#ifndef RUSEFI_ALL_MODULE_COMPILE_ONLY
#error "Audit-only Engine owner"
#endif
#include "esp_log.h"
#include <cstdlib>
#include <cmath>
#include <new>
#include <atomic>
#include <inttypes.h>
#include "port_microsecond_timer.h"
#include "scheduler_clock.h"
#include "defaults.h"
#include "board_overrides.h"
#include "rusefi_lua.h"
#include "lua_heap.h"
#include "engine_controller.h"
#include "native_wideband_ack.h"
void constructNativeEngine();
static unsigned checks=0;
static void check(bool ok) { ++checks; if (!ok) { ESP_LOGE("engine-link", "check %u failed", checks); std::abort(); } }
struct FixtureEvent { scheduling_s slot{}; efitick_t deadline=0; uint64_t actual=0; unsigned expected=0; unsigned order=0; bool isr=false; };
static std::atomic<unsigned> dispatched{0};
static FixtureEvent events[4];
static void recordEvent(FixtureEvent* ev) {
    ev->actual=esp32s3SchedulerTicks();
    ev->isr=xPortInIsrContext();
    ev->order=dispatched.fetch_add(1,std::memory_order_release);
}
static void engineTask(void*) {
    // Exercise the native ACK primitive only, with no CAN transport.
    static rusefi::esp32s3::NativeWidebandAck ack;
    ack.signal(); // unsolicited signal is discarded
    ack.begin();
    check(!ack.wait(0));
    ack.signal(); ack.signal();
    check(ack.wait(0)); check(!ack.wait(0));
    ack.end(); ack.end();
    ack.begin();
    check(xTaskCreatePinnedToCore([](void* p) {
        static_cast<rusefi::esp32s3::NativeWidebandAck*>(p)->signal();
        vTaskDelete(nullptr);
    }, "ack_fixture", 4096, &ack, 5, nullptr, 0) == pdPASS);
    check(ack.wait(1000));
    ack.end();
    ack.begin(); check(!ack.wait(25)); ack.end();
    ESP_LOGI("engine-link", "NATIVE ACK PASS | no CAN I/O");
    portInitMicrosecondTimer();
    check(esp32s3SchedulerClockReady());
    constructNativeEngine();
    ESP_LOGI("engine-link", "ENGINE CONSTRUCTED | bytes=%u", unsigned(sizeof(Engine)));
    check(engine->engineState.lua.fuelMult==1);
    check(engine->engineState.lua.fuelAdd==0);
    check(engine->ignitionState.luaTimingMult==1);
    check(std::isnan(engine->engineState.lua.engineTorque));
    engine->setConfig();
    ESP_LOGI("engine-link", "ENGINE CONFIG INITIALIZED");
    // Original in-memory calibration generators; never start the IO or control tasks.
    setDefaultBaseEngine();
    setDefaultFuel();
    setDefaultIgnition();
    setDefaultCranking();
    check(engineConfiguration->displacement==2);
    check(engineConfiguration->cylindersCount==4);
    check(engineConfiguration->injector.flow==200);
    check(engineConfiguration->cranking.rpm==550);
    check(engineConfiguration->fixedModeTiming==50);
    initDataStructures();
    check(engine->engineState.globalSparkCounter==1);
    for(auto& ev:engine->ignitionEvents.elements) check(ev.sparkCounter==1);
    ESP_LOGI("engine-link", "ENGINE DEFAULTS AND DATA STRUCTURES INITIALIZED");
    // Real pinned Lua interpreter, same original Engine instance, pure computation only.
    // Register a read-only fixture function, not the full rusEFI hook registry.
    {
        LuaHandle ls = lua_newstate(luaHeapAlloc, nullptr);
        check(ls != nullptr);
        luaL_requiref(ls,LUA_MATHLIBNAME,luaopen_math,1); lua_pop(ls,1);
        lua_register(ls,"fixtureDisplacement",[](lua_State* l){lua_pushnumber(l,engineConfiguration->displacement);return 1;});
        const char* script = "function calculate(x) return math.sqrt(x*x)+fixtureDisplacement() end";
        check(luaL_loadbufferx(ls,script,strlen(script),"@engine_fixture.lua","t")==LUA_OK);
        check(lua_pcall(ls,0,0,0)==LUA_OK);
        for(unsigned i=1;i<=256;++i){
            lua_getglobal(ls,"calculate");lua_pushnumber(ls,float(i));
            check(lua_pcall(ls,1,1,0)==LUA_OK);
            check(lua_isnumber(ls,-1));check(lua_tonumber(ls,-1)==float(i)+2);
            lua_pop(ls,1);check(lua_gettop(ls)==0);
        }
        lua_gc(ls,LUA_GCCOLLECT,0);
    }
    ESP_LOGI("engine-link", "ENGINE LUA VM PASS | calculations=256 | fixture read-only API");
    // Explicit mathematical fixture, not a vehicle tune.
    engineConfiguration->injectorFlowAsMassFlow=true;
    engineConfiguration->injector.flow=4;
    engineConfiguration->injectorCompensationMode=ICM_None;
    engineConfiguration->injectorNonlinearMode=INJ_None;
    engineConfiguration->useInjectorFlowLinearizationTable=false;
    for(auto& row:engineConfiguration->injector.battLagCorrTable) for(auto& x:row) x=1;
    auto& injector=engine->module<InjectorModelPrimary>().unmock();
    injector.prepare();
    for(unsigned i=1;i<=128;++i){
        const float mass=i*0.0001f;
        const float duration=mass/4*1000;
        check(std::abs(injector.getInjectionDuration(mass)-(duration+1))<0.001f);
        check(std::abs(injector.getFuelMassForDuration(duration)-mass)<0.000001f);
    }
    check(injector.getInjectionDuration(0)==0);
    ESP_LOGI("engine-link", "ENGINE INJECTOR MATH PASS");
    for(unsigned i=0;i<128;++i) {
        engine->engineState.lua.fuelMult=2;
        engine->engineState.lua.fuelAdd=5;
        engine->ignitionState.luaTimingMult=3;
        engine->ignitionState.luaTimingAdd=4;
        engine->engineState.lua.luaFuelCut=true;
        engine->engineState.lua.luaIgnCut=true;
        engine->resetLua();
        check(engine->engineState.lua.fuelMult==1);
        check(engine->engineState.lua.fuelAdd==0);
        check(engine->ignitionState.luaTimingMult==1);
        check(engine->ignitionState.luaTimingAdd==0);
        check(!engine->engineState.lua.luaFuelCut);
        check(!engine->engineState.lua.luaIgnCut);
    }
    // Exercise the actual scheduler owned by the original Engine, not a stand-in.
    uint64_t maxLate=0;
    for(unsigned round=0;round<128;++round){
        dispatched.store(0,std::memory_order_relaxed);
        auto start=getTimeNowNt();
        for(unsigned i=0;i<4;++i){
            auto& ev=events[i];
            ev.deadline=start+US2NT(2000+1000*i);
            ev.expected=i;ev.actual=0;ev.isr=false;
            check(engine->scheduler.schedule("fixture",&ev.slot,ev.deadline,action_s::make<recordEvent>(&ev)));
        }
        const auto limit=start+US2NT(100000);
        while(dispatched.load(std::memory_order_acquire)<4 && getTimeNowNt()<limit) vTaskDelay(1);
        check(dispatched.load(std::memory_order_acquire)==4);
        for(auto& ev:events){
            check(ev.isr);check(ev.order==ev.expected);check(ev.actual>=uint64_t(ev.deadline));
            auto late=ev.actual-uint64_t(ev.deadline);if(late>maxLate)maxLate=late;
        }
        check(!hasFirmwareError());
    }
    ESP_LOGI("engine-link", "ENGINE SCHEDULER PASS | events=512 | max_late_ticks=%" PRIu64,maxLate);
    ESP_LOGI("engine-link", "ENGINE CONSTRUCTION PASS | checks=%u | no module startup or I/O", checks);
    vTaskDelete(nullptr);
}
extern "C" void app_main() {
    if(xTaskCreatePinnedToCore(engineTask, "engine_construct", 8192, nullptr, 5, nullptr, 1)!=pdPASS) std::abort();
}
