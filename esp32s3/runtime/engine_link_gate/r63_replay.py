import json, pathlib as P, subprocess, concurrent.futures, hashlib, collections, sys
lab=P.Path('/tmp/ruslab'); repo=lab/'src/rusefi'; f=repo/'firmware'; out=lab/'r63-audit';out.mkdir(exist_ok=True)
base=json.load(open(lab/'engine-link/compile-base.json')); args=base['arguments']+['-DRUSEFI_ESP32S3_NATIVE_THREAD_RUNTIME=1','-DMODULE_FAN_CONTROL=1','-DMODULE_FUEL_PUMP=1']
status=json.load(open(lab/'r61-source-status.json'));paths=[x['source'] for x in status];assert len(paths)==421

def compile(path):
    src=f/path; obj=out/(path.replace('/','__')+'.o'); report=obj.with_suffix('.json')
    if report.exists(): return json.loads(report.read_text())
    if not src.is_file(): result={'source':path,'status':'missing','object':None,'error':'source absent'}
    else:
        a=args[:]
        if src.suffix=='.c':
            a[0]=a[0].replace('g++','gcc'); a=[x for x in a if not x.startswith('-std=') and not x.startswith('-Wno-register') and not x.startswith('-Wno-deprecated-enum-enum-conversion')]; i=a.index('-include');del a[i:i+2];a+=['-std=gnu11']
        if src.name=='isotp.cpp':a+=['-DHAL_USE_CAN=1']
        obj.unlink(missing_ok=True)
        r=subprocess.run(a+['-c','-o',str(obj),str(src)],cwd=base['directory'],capture_output=True,text=True)
        obj.with_suffix('.log').write_text(r.stdout+r.stderr)
        result={'source':path,'status':'compiled' if r.returncode==0 else 'failed','object':str(obj.relative_to(lab)) if r.returncode==0 else None,'error':next((x for x in r.stderr.splitlines() if 'error:' in x),None)}
    report.write_text(json.dumps(result));return result
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as ex:
    results=list(ex.map(compile,paths))
(lab/'r63-source-status.json').write_text(json.dumps(results,indent=2)+'\n');print(collections.Counter(x['status'] for x in results),flush=True)
print('regressions',[(x['source'],x['error']) for x,y in zip(results,status) if y['status']=='compiled' and x['status']!='compiled'],flush=True)
