import json,shlex,subprocess as sp,pathlib as P,concurrent.futures as cf
b=P.Path('/tmp/lab/build-full');out=P.Path('/tmp/r77');rows=json.loads((b/'compile_commands.json').read_text());paths=['console/binary/tunerstudio.cpp','console/binary/tunerstudio_commands.cpp','console/binary/tunerstudio_io.cpp','console/status_loop.cpp','controllers/modules/ethernet_console/ethernet_console.cpp','console/binary/tunerstudio_io_serial_ports.cpp','rusefi.cpp'];
def run(p):
 r=next(r for r in rows if r['file'].endswith('/firmware/'+p) and 'rusefi_full_engine_objects.dir' in r['command']); a=shlex.split(r['command']);a=[x.replace('-DEFI_TUNER_STUDIO=0','-DEFI_TUNER_STUDIO=1') for x in a];a.insert(1,'-DRUSEFI_NATIVE_TS_AUDIT=1');obj=out/(p.replace('/','_')+'.o');a[a.index('-o')+1]=str(obj);v=sp.run(a,cwd=r['directory'],stdout=sp.PIPE,stderr=sp.STDOUT);(out/(p.replace('/','_')+'.log')).write_bytes(v.stdout);return p,v.returncode
with cf.ThreadPoolExecutor(4) as ex:
 for p,rc in ex.map(run,paths):print(p,rc,flush=True)
