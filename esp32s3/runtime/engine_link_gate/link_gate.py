#!/usr/bin/env python3
"""Native executable link gate for the incomplete, no-I/O rusEFI runtime.
Requires compatible object-audit inputs and a previously linked ESP-IDF SDK fixture.
This is not a firmware build or a substitute for the original startup; never flash.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--audit-status', required=True, type=Path)
    p.add_argument('--object-root', required=True, type=Path)
    p.add_argument('--compile-base', required=True, type=Path,
                   help='JSON with directory and arguments; native audited C++ compiler flags only, no source/output')
    p.add_argument('--sdk-build', required=True, type=Path)
    p.add_argument('--sdk-target', required=True, help='Existing SDK ELF Ninja target')
    p.add_argument('--exclude-link-input', action='append', default=[],
                   help='Exact fixture input token to remove from the SDK link command')
    p.add_argument('--output', required=True, type=Path)
    args = p.parse_args()
    gate = Path(__file__).resolve().parent
    firmware = gate.parents[2] / 'firmware'
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    base = json.loads(args.compile_base.read_text())
    cmd = base['arguments']
    if not any(x == '-DRUSEFI_ALL_MODULE_COMPILE_ONLY=1' for x in cmd):
        raise RuntimeError('Expected compile-audit-only configuration')
    for name, source in [('owner', gate/'engine_owner.cpp'),
                         ('live_data', firmware/'console/binary/live_data.cpp'),
                         ('native_diagnostics', gate/'native_diagnostics.cpp')]:
        obj = out/(name+'.o')
        obj.unlink(missing_ok=True)
        r = subprocess.run(cmd+['-DMODULE_FAN_CONTROL=1','-DMODULE_FUEL_PUMP=1',
                                '-c','-o',str(obj),str(source)],
                           cwd=base['directory'],capture_output=True,text=True)
        (out/(name+'.log')).write_text(r.stdout+r.stderr)
        if r.returncode or not obj.is_file():
            raise RuntimeError(f'{name} compile failed; see {out/(name+".log")}')
    status = json.loads(args.audit_status.read_text())
    sources = [x for x in status if x['status']=='compiled']
    if len({x['source'] for x in sources}) != len(sources):
        raise RuntimeError('Duplicate source objects')
    objects = [(args.object_root / x['object']).resolve() for x in sources
               if x['source'] != 'console/binary/live_data.cpp']
    if len(objects)!=len(sources)-1 or not all(x.is_file() for x in objects):
        raise RuntimeError('Missing objects or live_data object')
    objects += [out/'live_data.o',out/'native_diagnostics.o']
    compiler=Path(cmd[0]); ld=compiler.with_name(compiler.name.replace('g++','ld'))
    combined=out/'combined.o'
    combined.unlink(missing_ok=True)
    link=subprocess.run([str(ld),'-r','-o',str(combined),*map(str,objects)],capture_output=True,text=True)
    (out/'relocatable.log').write_text(link.stdout+link.stderr)
    if link.returncode: raise RuntimeError('Relocatable link failed')
    lines=subprocess.check_output(['ninja','-t','commands',args.sdk_target],cwd=args.sdk_build,text=True).splitlines()
    raw=shlex.split(lines[-1])
    if raw[:2]!=[':', '&&'] or raw[-2:]!=['&&', ':']:
        raise RuntimeError('Unrecognized SDK link command')
    link_args=raw[2:-2]
    exclusions=['esp-idf/main/libmain.a',*args.exclude_link_input]
    missing=set(exclusions)-set(link_args)
    if missing: raise RuntimeError(f'Fixture inputs not found: {missing}')
    link_args=[x for x in link_args if x not in exclusions]
    elf=out/'engine.elf'
    elf.unlink(missing_ok=True)
    i=link_args.index('-o');link_args[i+1]=str(elf)
    link_args[i:i]=[str(out/'owner.o'),str(combined)]
    link_args=[('-Wl,--Map='+str(out/'engine.map')) if x.startswith('-Wl,--Map=') else x for x in link_args]
    (out/'link-command.json').write_text(json.dumps(link_args,indent=2)+'\n')
    r=subprocess.run(link_args,cwd=args.sdk_build,capture_output=True,text=True)
    (out/'link.log').write_text(r.stdout+r.stderr)
    symbols=sorted(set(re.findall(r"undefined reference to [`']([^'`]+)'",r.stderr)))
    filt=compiler.with_name(compiler.name.replace('g++','c++filt'))
    demangled=subprocess.check_output([str(filt),*symbols],text=True).splitlines() if symbols else []
    report={'scope':'Incomplete no-I/O executable link gate. No engine execution asserted.',
            'application_objects':len(sources),'native_diagnostic_objects':1,'owner_objects':1,
            'combined_sha256':hashlib.sha256(combined.read_bytes()).hexdigest(),
            'returncode':r.returncode,'unresolved_symbols':demangled,
            'elf_exists':elf.is_file()}
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
    return r.returncode

if __name__=='__main__':
    raise SystemExit(main())
