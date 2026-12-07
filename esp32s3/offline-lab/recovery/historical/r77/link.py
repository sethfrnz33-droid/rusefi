import pathlib as P,json,subprocess as sp,shlex,hashlib
root=P.Path('/tmp/lab/rusefi');b=P.Path('/tmp/lab/build-ts');sdk=P.Path('/tmp/lab/build-full');gate=root/'esp32s3/runtime/engine_link_gate';out=P.Path('/tmp/r77/link');out.mkdir(exist_ok=True)
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
assert (b/'config/sdkconfig.h').read_bytes()==(sdk/'config/sdkconfig.h').read_bytes()
rows=[]
for r in json.loads((b/'compile_commands.json').read_text()):
 a=shlex.split(r['command']);
 if any('rusefi_full_engine_objects.dir' in x for x in a): rows.append((r,a,(P.Path(r['directory'])/a[a.index('-o')+1]).resolve()))
assert len(rows)==428 and all(x[2].is_file() for x in rows),len(rows)
assert all('-DEFI_TUNER_STUDIO=1' in a and '-DRUSEFI_NATIVE_TS_AUDIT=1' in a for _,a,_ in rows)
manifest=set((root/'esp32s3/runtime/full-engine-sources.txt').read_text().splitlines());mapped={str(P.Path(r['file']).relative_to(root/'firmware')) if '/firmware/' in r['file'] else 'ext/lua/'+P.Path(r['file']).name for r,a,obj in rows};assert manifest<=mapped,manifest-mapped
(out/'inventory.json').write_text(json.dumps([dict(source=r['file'],object=str(obj),sha256=sha(obj)) for r,a,obj in rows],indent=2))
print('application objects',len(manifest),'native support',len(rows)-len(manifest),flush=True)
def fixture(name,source='controllers/engine_controller.cpp'):
 r,a,_=next(x for x in rows if x[0]['file'].endswith('/'+source));a=a.copy();i=a.index('-o');del a[i:i+2];a.remove('-c');a.remove(r['file']);p=sp.run(a+['-c',str(gate/(name+'.cpp')),'-o',str(out/(name+'.o'))],cwd=r['directory'],stdout=sp.PIPE,stderr=sp.STDOUT);(out/(name+'.log')).write_bytes(p.stdout);print(name,p.returncode,flush=True)
 if p.returncode: print(p.stdout.decode(errors='replace')[-8000:],flush=True);raise SystemExit(1)
 return out/(name+'.o')
owner=fixture('r75_startup_owner');loop=fixture('r77_ts_loopback','hw_layer/ports/esp32s3/native_ts_socket.cpp');diag=fixture('native_diagnostics');can=fixture('can_board_unavailable');ld=rows[0][1][0].replace('g++','ld')
objs=[str(x[2]) for x in rows]+[str(diag),str(can),str(loop)];p=sp.run([ld,'-r','-o',str(out/'combined.o'),*objs],cwd=b,stdout=sp.PIPE,stderr=sp.STDOUT);(out/'reloc.log').write_bytes(p.stdout);print('combined',p.returncode,flush=True);assert not p.returncode
args=json.loads(P.Path('/tmp/r76d/link-command.json').read_text());args=[str(owner) if x.endswith('/r75_startup_owner.o') else str(out/'combined.o') if x.endswith('/combined.o') else str(out/'engine.elf') if x.endswith('/engine.elf') else '-Wl,--Map='+str(out/'engine.map') if x.startswith('-Wl,--Map=') else x for x in args];(out/'link-command.json').write_text(json.dumps(args,indent=2));p=sp.run(args,cwd=sdk,stdout=sp.PIPE,stderr=sp.STDOUT);(out/'link.log').write_bytes(p.stdout);print('link',p.returncode,flush=True);print(p.stdout.decode(errors='replace')[-10000:],flush=True);raise SystemExit(p.returncode)
