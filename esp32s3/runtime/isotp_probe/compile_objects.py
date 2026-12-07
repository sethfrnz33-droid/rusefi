#!/usr/bin/env python3
"""Compile the emulator-only fixture and real ISO-TP object from a bench SDK database.
The probe substitutes only the test transport. Never link the fixture to an ECU.
"""
import argparse, json, os, pathlib as P, shlex, subprocess
p=argparse.ArgumentParser(description=__doc__)
p.add_argument("bench_compile_commands",type=P.Path)
p.add_argument("--output",required=True,type=P.Path)
args=p.parse_args()
r=P.Path(__file__).resolve().parents[1]
root=r.parents[1]
f=root/"firmware"
out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
entry=next(x for x in json.loads(args.bench_compile_commands.read_text()) if x["file"].replace("\\","/").endswith("/bench/main/main.cpp"))
cmd=entry.get("arguments") or shlex.split(entry["command"])
cmd=[x for x in cmd if not (x.startswith("-I") and str(root) in x) and not x.startswith("-DRUSEFI")]
i=cmd.index("-o");del cmd[i:i+2];cmd.remove("-c");cmd.remove(entry["file"])
cmd=[x for x in cmd if not x.startswith("-std=")]
cmd+=["-std=gnu++20","-fmax-errors=4","-fdiagnostics-color=never",
 "-I"+str(r/"main"),"-I"+str(r/"main/generated_proteus_f7"),"-I"+str(f/"libfirmware/util/include"),
 "-I"+str(f/"controllers/generated"),"-I"+str(f/"hw_layer/ports/esp32s3"),
 "-I"+str(f/"config/boards"),"-I"+str(f/"live_data_generated"),
 '-DMETA_GENERATED_H_OVERRIDE="rusefi_generated_proteus_f7.h"',
 '-DMETA_ENGINE_GENERATED_H_OVERRIDE="engine_configuration_generated_structures_proteus_f7.h"']
for d in ("controllers","util","hw_layer","init","console","ext_algo","development","libfirmware/util/include","config/engines","config"):
 for path in [f/d,*sorted((f/d).rglob("*"))]:
  if path.is_dir() and "ports" not in path.parts and "boards" not in path.parts and (any(path.glob("*.h")) or path==f/d):
   cmd.append("-I"+str(path))
cmd+=["-D"+flag+"=1" for flag in "EFI_ENGINE_CONTROL EFI_SHAFT_POSITION_INPUT EFI_SIGNAL_EXECUTOR_ONE_TIMER EFI_IDLE_CONTROL EFI_HPFP EFI_ALTERNATOR_CONTROL EFI_HD_ACR EFI_VVT_PID EFI_BOOST_CONTROL EFI_LAUNCH_CONTROL EFI_LTFT_CONTROL EFI_MISFIRE_DETECTION EFI_ETHERNET MODULE_VVL_CONTROLLER MODULE_CHECK_ENGINE_LIGHT MODULE_MIL MODULE_DTC_MANAGER EFI_LUA EFI_CAN_SUPPORT EFI_TCU EFI_ELECTRONIC_THROTTLE_BODY EFI_ANTILAG_SYSTEM EFI_AUX_VALVES ROTATIONAL_IDLE_CONTROLLER EFI_FILE_LOGGING".split()]
cmd+=["-include",str(r/"engine_compile_pch.h"),"-I"+str(r),
 "-I"+str(P.Path(os.environ["IDF_PATH"])/"components/fatfs/src"),
 "-DRUSEFI_ALL_MODULE_COMPILE_ONLY=1","-DEFI_TOOTH_LOGGER_STATICBUFFER_COUNT=4",
 "-I"+str(f/"libfirmware/can"),"-DRUSEFI_ESP32S3_NATIVE_CAN_QUEUE=1","-DHAL_USE_CAN=1"]
for name,path in [("isotp",f/"controllers/can/isotp/isotp.cpp"),("fixture",P.Path(__file__).with_name("fixture.cpp"))]:
 subprocess.run(cmd+["-c","-o",str(out/(name+".o")),str(path)],cwd=entry["directory"],check=True)
subprocess.run([cmd[0],"-Os","-ffunction-sections","-fdata-sections",
 "-I"+str(f/"libfirmware/util/include"),"-c",str(f/"libfirmware/util/src/rusefi_math.cpp"),
 "-o",str(out/"math.o")],check=True)
