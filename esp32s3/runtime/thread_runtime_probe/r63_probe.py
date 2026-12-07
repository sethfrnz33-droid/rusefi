import pathlib as P, subprocess, json
lab=P.Path('/tmp/ruslab');r=lab/'src/rusefi';out=lab/'r63-probe';out.mkdir(exist_ok=True)
base=json.load(open(lab/'engine-link/compile-base.json'));a=base['arguments']+['-DRUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME=1','-DMODULE_FAN_CONTROL=1','-DMODULE_FUEL_PUMP=1']
for name,src in [('runtime',r/'firmware/hw_layer/ports/esp32s3/native_thread_runtime.cpp'),('fixture',r/'esp32s3/runtime/thread_runtime_probe/fixture.cpp')]:
 p=subprocess.run(a+['-c','-o',str(out/(name+'.o')),str(src)],cwd=base['directory'],capture_output=True,text=True);(out/(name+'.log')).write_text(p.stdout+p.stderr);print(name,p.returncode);assert p.returncode==0
args=json.load(open(lab/'r62-gate/link-command.json'));args=[x for x in args if x not in [str(lab/'r62-gate/owner.o'),str(lab/'r62-gate/combined.o')]];i=args.index('-o');args[i+1]=str(out/'probe.elf');args[i:i]=[str(out/'fixture.o'),str(out/'runtime.o')];args=[('-Wl,--Map='+str(out/'probe.map')) if x.startswith('-Wl,--Map=') else x for x in args];p=subprocess.run(args,cwd=lab/'cli-build',capture_output=True,text=True);(out/'link.log').write_text(p.stdout+p.stderr);print('link',p.returncode);assert p.returncode==0
