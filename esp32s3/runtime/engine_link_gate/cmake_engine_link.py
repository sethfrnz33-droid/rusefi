#!/usr/bin/env python3
"""Inventory an explicitly fresh full CMake object build and attempt an offline ELF link.

No missing objects are invented. Requires a compatible, already built SDK
fixture; the temporary owner exercises only the no-I/O Engine construction gate.
Never flash the resulting image, even if the partial application link succeeds.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--build-log', type=Path, required=True)
    p.add_argument('--sdk-build', type=Path, required=True)
    p.add_argument('--sdk-target', required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--ethernet-refusal-guard', action='store_true',
                   help='Use the existing fatal refusal guard; not an Ethernet implementation')
    a = p.parse_args()
    root = Path(__file__).resolve().parents[3]
    firmware = root / 'firmware'
    build = a.build.resolve()
    sdk = a.sdk_build.resolve()
    out = a.output.resolve()
    out.mkdir(parents=True, exist_ok=False)
    config = build / 'config/sdkconfig.h'
    if config.read_bytes() != (sdk / 'config/sdkconfig.h').read_bytes():
        raise RuntimeError('SDK configurations differ')
    manifest = set((root / 'esp32s3/runtime/full-engine-sources.txt').read_text().splitlines())
    entries = {}
    for row in json.loads((build / 'compile_commands.json').read_text()):
        cmd = shlex.split(row['command'])
        if not any('rusefi_full_engine_objects.dir' in x for x in cmd):
            continue
        source = str(Path(row['file']).resolve().relative_to(firmware))
        if source in entries:
            raise RuntimeError(f'Duplicate application source: {source}')
        obj = (Path(row['directory']) / cmd[cmd.index('-o') + 1]).resolve()
        entries[source] = (row, cmd, obj)
    if not manifest <= entries.keys():
        raise RuntimeError(f'Missing target registrations: {manifest - entries.keys()}')
    # A failed source must not be counted just because an older object exists.
    # The input log must be the complete fresh build log, with any later targeted
    # rebuilds recorded separately. Do not use this script on a stale build tree.
    log = a.build_log.read_text(errors='replace')
    failed = set()
    for line in log.splitlines():
        if line.startswith('FAILED:') and 'rusefi_full_engine_objects.dir' in line:
            # Ninja prints the output path, sometimes followed by extra outputs.
            failed.add((build / line.split()[1]).resolve())
    statuses = []
    objects = []
    for name, (_, _, obj) in sorted(entries.items()):
        passed = obj.is_file() and obj not in failed
        record = {'source': name, 'application_manifest': name in manifest,
                  'compiled': passed, 'object': str(obj.relative_to(build))}
        if passed:
            record['object_sha256'] = sha(obj)
            objects.append(str(obj))
        statuses.append(record)
    total = sum(x['application_manifest'] and x['compiled'] for x in statuses)
    report = {'scope': 'Incomplete object audit and no-I/O executable link only; not production or execution evidence.',
              'application_compiled': total, 'application_total': len(manifest),
              'native_support_compiled': sum(not x['application_manifest'] and x['compiled'] for x in statuses),
              'native_support_total': len(entries) - len(manifest),
              'build_log_sha256': sha(a.build_log), 'compile_database_sha256': sha(build / 'compile_commands.json'),
              'sdkconfig_sha256': sha(config), 'ethernet_refusal_guard': a.ethernet_refusal_guard,
              'sources': statuses}
    report_path = out / 'report.json'
    def save():
        report_path.write_text(json.dumps(report, indent=2) + '\n')
    save()
    row, cmd, _ = entries['controllers/engine_controller.cpp']
    base = list(cmd)
    i = base.index('-o'); del base[i:i+2]
    base.remove('-c'); base.remove(row['file'])
    gate = Path(__file__).resolve().parent
    owner = out / 'owner.o'
    extra = [('owner', gate/'r65_engine_owner.cpp'), ('diagnostics', gate/'native_diagnostics.cpp')]
    if a.ethernet_refusal_guard:
        if any(x['source'] == 'controllers/modules/ethernet_console/ethernet_console.cpp' and x['compiled'] for x in statuses):
            raise RuntimeError('Cannot use refusal guard alongside real Ethernet module')
        extra.append(('ethernet_refusal', gate/'ethernet_unavailable.cpp'))
    for name, path in extra:
        obj = out/(name+'.o')
        result = subprocess.run(base+['-c','-o',str(obj),str(path)],cwd=row['directory'],capture_output=True,text=True)
        (out/(name+'.log')).write_text(result.stdout+result.stderr)
        if result.returncode:
            report['fixture_compile_failure'] = name; save(); return result.returncode
        if name != 'owner': objects.append(str(obj))
    compiler = Path(base[0]); ld = compiler.with_name(compiler.name.replace('g++','ld'))
    combined = out/'combined.o'
    r = subprocess.run([str(ld),'-r','-o',str(combined),*objects],capture_output=True,text=True)
    (out/'relocatable.log').write_text(r.stdout+r.stderr)
    report['relocatable'] = {'returncode':r.returncode,'objects':len(objects)}
    if r.returncode: save(); return r.returncode
    report['relocatable']['sha256']=sha(combined)
    raw=shlex.split(subprocess.check_output(['ninja','-t','commands',a.sdk_target],cwd=sdk,text=True).splitlines()[-1])
    if raw[:2] != [':','&&'] or raw[-2:] != ['&&',':']:
        raise RuntimeError('Unexpected SDK link command')
    args=raw[2:-2]
    args.remove('esp-idf/main/libmain.a')
    elf=out/'engine.elf'; i=args.index('-o'); args[i+1]=str(elf); args[i:i]=[str(owner),str(combined)]
    args=[('-Wl,--Map='+str(out/'engine.map')) if x.startswith('-Wl,--Map=') else x for x in args]
    (out/'link-command.json').write_text(json.dumps(args,indent=2)+'\n')
    r=subprocess.run(args,cwd=sdk,capture_output=True,text=True)
    (out/'link.log').write_text(r.stdout+r.stderr)
    syms=sorted(set(re.findall(r"undefined reference to [`']([^'`]+)'",r.stderr)))
    demangled=subprocess.check_output([str(ld).replace('-ld','-c++filt'),*syms],text=True).splitlines() if syms else []
    report['executable_link']={'returncode':r.returncode,'unresolved':demangled,'elf_exists':elf.is_file(),
                              'link_log_sha256':sha(out/'link.log')}
    if elf.is_file(): report['executable_link']['elf_sha256']=sha(elf)
    save()
    print(json.dumps({k:v for k,v in report.items() if k!='sources'},indent=2))
    return r.returncode


if __name__=='__main__':
    raise SystemExit(main())
