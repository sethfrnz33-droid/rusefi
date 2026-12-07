import json,pathlib as P,subprocess,concurrent.futures,collections,sys
lab=P.Path('/tmp/ruslab'); root=lab/'src/rusefi';f=root/'firmware';out=lab/'r65-audit';out.mkdir(exist_ok=True)
base=json.load(open(lab/'engine-link/compile-base.json')); args=base['arguments']+['-DRUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME=1','-DMODULE_FAN_CONTROL=1','-DMODULE_FUEL_PUMP=1']+['-I'+str(f/p) for p in ['ext/lua','controllers/lua/luaaa','ext/magic_enum/include/magic_enum','hw_layer/ports']]
prev=json.load(open(lab/'r63-source-status.json'))
def compile(x):
 path=x['source'];src=f/path;obj=out/(path.replace('/','__')+'.o');report=obj.with_suffix('.json')
 if report.exists():return json.loads(report.read_text())
 if x['status']=='compiled' and '--full' not in sys.argv:return x
 a=args[:]
 if src.suffix=='.c':
  a[0]=a[0].replace('g++','gcc');a=[x for x in a if not x.startswith('-std=') and not x.startswith('-Wno-register') and not x.startswith('-Wno-deprecated-enum-enum-conversion')];i=a.index('-include');del a[i:i+2];a+=['-std=gnu11']
 if src.name=='isotp.cpp':a+=['-DHAL_USE_CAN=1']
 obj.unlink(missing_ok=True)
 r=subprocess.run(a+['-c','-o',str(obj),str(src)],cwd=base['directory'],capture_output=True,text=True);obj.with_suffix('.log').write_text(r.stdout+r.stderr)
 result={'source':path,'status':'compiled' if r.returncode==0 else 'failed','object':str(obj.relative_to(lab)) if r.returncode==0 else None,'error':next((x for x in r.stderr.splitlines() if 'error:' in x),None)};report.write_text(json.dumps(result));print(path,result['status'],result['error'] or '',flush=True);return result
with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:results=list(ex.map(compile,prev))
(lab/'r65-source-status.json').write_text(json.dumps(results,indent=2)+'\n');print(collections.Counter(x['status'] for x in results),flush=True)
