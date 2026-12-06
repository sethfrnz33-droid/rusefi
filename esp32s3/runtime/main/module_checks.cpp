#include "pch.h"
#include "example_module.h"

// Actual upstream module via its base interface; not Engine::engineModules dispatch.
unsigned runModuleChecks(){
    ExampleModule example;
    EngineModule& module=example;
    unsigned checks=0;
    auto require=[&](bool value){++checks;if(!value)std::abort();};
    require(example.liveDataExampleField==0);
    module.initNoConfiguration();
    module.setDefaultConfiguration();
    module.onConfigurationChange(engineConfiguration);
    for(unsigned i=0;i<256;++i){
        example.liveDataExampleField=float(i);
        module.onSlowCallback();
        require(example.liveDataExampleField==8);
        module.onFastCallback();
        require(example.liveDataExampleField==8);
    }
    module.onIgnitionStateChanged(false);
    module.onEngineStop();
    require(!module.needsDelayedShutoff());
    return checks;
}
