#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <cstdarg>
#include "cli_registry.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
static unsigned checks=0,calls=0,caseErrors=0,duplicateErrors=0,overflows=0;
static float floats[4];static int ints[2];static char lastLog[256];
static void check(bool ok){++checks;if(!ok){ESP_LOGE("cli","failed check %u log=%s",checks,lastLog);std::abort();}}
namespace priv { void efiPrintfInternal(const char* f,...){va_list a;va_start(a,f);vsnprintf(lastLog,sizeof lastLog,f,a);va_end(a);} }
void onCliCaseError(const char*){++caseErrors;}
void onCliDuplicateError(const char*){++duplicateErrors;}
void onCliOverflowError(){++overflows;}
static void run(const char* line,bool valid){char b[160];snprintf(b,sizeof b,"%s",line);auto before=calls;handleConsoleLine(b);check(calls==before+unsigned(valid));}
extern "C" void app_main(){
 resetConsoleActions();
 addConsoleActionI("probeint",[](int x){++calls;ints[0]=x;});
 addConsoleActionII("probeii",[](int x,int y){++calls;ints[0]=x;ints[1]=y;});
 addConsoleActionF("probef",[](float x){++calls;floats[0]=x;});
 addConsoleActionNANF("probenan",[](float x){++calls;floats[0]=x;});
 addConsoleActionFF("probeff",[](float x,float y){++calls;floats[0]=x;floats[1]=y;});
 addConsoleActionFFF("probefff",[](float x,float y,float z){++calls;floats[0]=x;floats[1]=y;floats[2]=z;});
 addConsoleActionFFFF("probeffff",[](float x,float y,float z,float w){++calls;floats[0]=x;floats[1]=y;floats[2]=z;floats[3]=w;});
 addConsoleActionIF("probeif",[](int x,float y){++calls;ints[0]=x;floats[0]=y;});
 addConsoleAction("ProbeCase",[](){++calls;});check(caseErrors==1);
 addConsoleAction("probeint",[](){++calls;});check(duplicateErrors==1);
 for(unsigned i=0;i<128;++i){
  run("probeint -42",true);check(ints[0]==-42);
  run("probeint 2147483647",true);check(ints[0]==2147483647);
  run("probeint 2147483648",false);run("probeint abc",false);run("probeint 12x",false);
  run("probeii 3 -7",true);check(ints[0]==3&&ints[1]==-7);
  run("probeii 3 nope",false);run("probeii 3",false);
  run("probef 12.5",true);check(floats[0]==12.5f);run("probef nan",false);
  run("probenan nan",true);check(std::isnan(floats[0]));
  run("probeff 1.25 2.5",true);check(floats[0]==1.25f&&floats[1]==2.5f);
  run("probefff 1 2 3",true);check(floats[0]==1&&floats[1]==2&&floats[2]==3);
  run("probeffff 1 2 3 4",true);check(floats[0]==1&&floats[1]==2&&floats[2]==3&&floats[3]==4);
  run("probeif 4 2.5",true);check(ints[0]==4&&floats[0]==2.5f);run("probeif nope 2.5",false);
  run("probeint 1 2",false);run("no_such_probe",false);
  if((i&15)==0)vTaskDelay(1);
 }
 check(overflows==0);ESP_LOGI("cli","CLI PROBE PASS | assertions=%u | callbacks=%u | no ECU commands",checks,calls);
}
