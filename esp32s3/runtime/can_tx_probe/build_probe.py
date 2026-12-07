#!/usr/bin/env python3
import json, pathlib as P, shlex, subprocess, sys
sdk=P.Path(sys.argv[1]).resolve(); out=P.Path(sys.argv[2]).resolve(); out.mkdir(parents=True,exist_ok=True)
probe=P.Path(__file__).resolve().parent; root=probe.parents[2]; f=root/'firmware'
entry=next(x for x in json.load(open(sdk/'compile_commands.json')) if x['file'].endswith('/virtual_timer_probe/main/main.cpp'))
a=shlex.split(entry['command']); a.remove('-c');a.remove(entry['file']);i=a.index('-o');del a[i:i+2]
a=[x for x in a if not x.startswith('-I') or '/virtual_timer_probe/main' not in x];a=[x for x in a if not x.startswith('-std=')];a+=['-std=gnu++20','-DEFI_CAN_SUPPORT=1','-DEFI_TUNER_STUDIO=0','-DEFI_PROD_CODE=0','-DEFI_SIMULATOR=0','-I'+str(root/'esp32s3/runtime')]
a.insert(1, "-I"+str(probe/"main"))
for rel in ['controllers/can','hw_layer/drivers/can','hw_layer/ports/esp32s3','libfirmware/util/include','libfirmware/util/include/rusefi','libfirmware/util/include/rusefi/containers']:
 a.append('-I'+str(f/rel))
objs=[]
for name,source in [('fixture',probe/'main/main.cpp'),('can_msg_tx',f/'hw_layer/drivers/can/can_msg_tx.cpp'),('categories',f/'hw_layer/drivers/can/auto_generated_can_category.cpp')]:
 obj=out/(name+'.o'); objs.append(str(obj)); subprocess.run(a+['-c','-o',str(obj),str(source)],cwd=entry['directory'],check=True)
cmd=shlex.split(subprocess.check_output(['ninja','-t','commands','rusefi_virtual_timer_probe.elf'],cwd=sdk,text=True).splitlines()[-1]);assert cmd[:2]==[':','&&'] and cmd[-2:]==['&&',':'];cmd=cmd[2:-2];assert 'esp-idf/main/libmain.a' in cmd;cmd.remove('esp-idf/main/libmain.a');i=cmd.index('-o');cmd[i+1]=str(out/'probe.elf');cmd[i:i]=objs;cmd=[('-Wl,--Map='+str(out/'probe.map')) if x.startswith('-Wl,--Map=') else x for x in cmd];subprocess.run(cmd,cwd=sdk,check=True)
