#!/usr/bin/env python3
"""Link the native watchdog test against the existing R66 SDK build."""
import json, pathlib as P, shlex, subprocess, sys
sdk=P.Path(sys.argv[1]).resolve(); out=P.Path(sys.argv[2]).resolve(); out.mkdir(parents=True,exist_ok=True)
probe=P.Path(__file__).resolve().parent; root=probe.parents[2]; f=root/'firmware'
entry=next(x for x in json.load(open(sdk/'compile_commands.json')) if x['file'].endswith('/virtual_timer_probe/main/main.cpp'))
a=shlex.split(entry['command']); a.remove('-c');a.remove(entry['file']);i=a.index('-o');del a[i:i+2]
a=[x for x in a if not x.startswith('-I') or '/virtual_timer_probe/main' not in x]
a+=['-I'+str(f/'hw_layer/ports/esp32s3')]
for expire in [0,1,2]:
    objs=[]
    for name,source in [('fixture',probe/'main.cpp'),('watchdog',f/'hw_layer/ports/esp32s3/native_engine_watchdog.cpp')]:
        obj=out/(name+str(expire)+'.o');objs.append(str(obj));subprocess.run(a+[f'-DPROBE_EXPIRE={expire}','-c','-o',str(obj),str(source)],cwd=entry['directory'],check=True)
    cmd=shlex.split(subprocess.check_output(['ninja','-t','commands','rusefi_virtual_timer_probe.elf'],cwd=sdk,text=True).splitlines()[-1]);assert cmd[:2]==[':','&&'] and cmd[-2:]==['&&',':'];cmd=cmd[2:-2];cmd.remove('esp-idf/main/libmain.a');i=cmd.index('-o');cmd[i+1]=str(out/f'probe{expire}.elf');cmd[i:i]=objs;cmd=[('-Wl,--Map='+str(out/f'probe{expire}.map')) if x.startswith('-Wl,--Map=') else x for x in cmd];subprocess.run(cmd,cwd=sdk,check=True)
