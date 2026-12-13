#!/usr/bin/env python3
"""Rebuild/link/run R77-R78 offline owners; never flash a device."""
import argparse, hashlib, json, os, pathlib, re, shlex, subprocess, sys
P = pathlib.Path

def sha(p):
    with p.open('rb') as f: return hashlib.file_digest(f, 'sha256').hexdigest()

def run(args, cwd, log):
    with log.open('wb') as f:
        rc = subprocess.run([str(x) for x in args], cwd=cwd, stdout=f, stderr=subprocess.STDOUT).returncode
    if rc: raise RuntimeError(f'exit {rc}: {log}')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    for key in ('root','build','sdk','emu','out'): p.add_argument('--'+key,type=P,required=True)
    p.add_argument('--mode',choices=('tcp','sweep','trigger','load','dispatch','capture','storage','storage-recovery','map','sent-sensor','sent-pipeline','sent-irq-registry','sent-dual-irq'),default='load')
    p.add_argument('--jobs',type=int,default=8)
    p.add_argument('--configure',action='store_true',help='Configure fresh identical TS-enabled ESP-IDF build trees before replay (requires exported IDF environment)')
    p.add_argument('--capture-handler-trace',action='store_true',help='Measure handler latency; instrumentation adds overhead')
    p.add_argument('--capture-same-core',action='store_true',help='Compare timer source on engine core (experimental)')
    p.add_argument('--capture-early-queue',action='store_true',help='Compare queue handoff before alarm rearm (experimental)')
    a=p.parse_args()
    if (a.capture_handler_trace or a.capture_same_core or a.capture_early_queue) and a.mode!='capture':
        p.error('capture diagnostic options require --mode capture')
    root,b,sdk,emu,out=(getattr(a,k).resolve() for k in ('root','build','sdk','emu','out'))
    out.mkdir(parents=True,exist_ok=False)
    gate=root/'esp32s3/runtime/engine_link_gate'
    if a.configure:
        for i, target in enumerate(dict.fromkeys((b,sdk))):
            if target.exists() and any(target.iterdir()):
                raise RuntimeError(f'--configure requires an empty build directory: {target}')
            run([sys.executable, P(os.environ['IDF_PATH'])/'tools/idf.py','-B',target,'-DIDF_TARGET=esp32s3','-DRUSEFI_FULL_ENGINE_SOURCE_SET=ON','-DRUSEFI_NATIVE_TS_AUDIT=ON','-DRUSEFI_NATIVE_STORAGE_AUDIT='+('ON' if a.mode in ('storage','storage-recovery','map','sent-sensor','sent-pipeline','sent-irq-registry','sent-dual-irq') else 'OFF'),'-DRUSEFI_NATIVE_MAP_AUDIT='+('ON' if a.mode=='map' else 'OFF'),'-DRUSEFI_NATIVE_SENT_SENSOR_AUDIT='+('ON' if a.mode in ('sent-sensor','sent-pipeline','sent-irq-registry','sent-dual-irq') else 'OFF'),'reconfigure'],root/'esp32s3/runtime',out/f'configure-{i}.log')
    run(['ninja','-j',a.jobs,'rusefi_full_engine_objects'],b,out/'build.log')
    run(['ninja','-j',a.jobs,'rusefi_esp32s3_runtime.elf','bootloader','partition_table'],sdk,out/'sdk.log')
    assert (b/'config/sdkconfig.h').read_bytes()==(sdk/'config/sdkconfig.h').read_bytes(), 'SDK config mismatch'
    manifest=set((root/'esp32s3/runtime/full-engine-sources.txt').read_text().splitlines())
    rows=[]; names=set()
    for r in json.loads((b/'compile_commands.json').read_text()):
        cmd=shlex.split(r['command'])
        if not any('rusefi_full_engine_objects.dir' in x for x in cmd): continue
        src=P(r['file']).resolve(); obj=(P(r['directory'])/cmd[cmd.index('-o')+1]).resolve()
        if src.is_relative_to(root/'firmware'): name=str(src.relative_to(root/'firmware'))
        elif src.is_relative_to(root/'esp32s3/offline-lab/pinned-sources/lua'): name='ext/lua/'+src.name
        else: raise RuntimeError(f'Unexpected source {src}')
        assert name not in names and obj.is_file(),name
        assert '-DEFI_TUNER_STUDIO=1' in cmd and '-DRUSEFI_NATIVE_TS_AUDIT=1' in cmd,name
        assert ('-DRUSEFI_NATIVE_STORAGE_AUDIT=1' in cmd)==(a.mode in ('storage','storage-recovery','map','sent-sensor','sent-pipeline','sent-irq-registry','sent-dual-irq')), 'Storage audit build flag does not match requested mode'
        assert ('-DRUSEFI_NATIVE_MAP_AUDIT=1' in cmd)==(a.mode=='map'), 'MAP audit build flag does not match requested mode'
        if a.mode=='map':
            assert '-DEFI_MAP_AVERAGING=1' in cmd and '-DMODULE_MAP_AVERAGING=1' in cmd
        assert ('-DRUSEFI_NATIVE_SENT_SENSOR_AUDIT=1' in cmd)==(a.mode in ('sent-sensor','sent-pipeline','sent-irq-registry','sent-dual-irq')), 'SENT sensor audit build flag mismatch'
        names.add(name);rows.append((r,cmd,obj,name))
    assert len(manifest)==421 and manifest<=names and len(rows)==428, 'Incomplete source manifest'
    (out/'inventory.json').write_text(json.dumps([dict(source=n,object=str(o),sha256=sha(o)) for _,_,o,n in rows],indent=2)+'\n')
    def fixture(name,source='controllers/engine_controller.cpp',defines=()):
        r,cmd,_,_=next(x for x in rows if x[3]==source)
        cmd=cmd.copy(); obj=out/(name+'.o');cmd[cmd.index('-o')+1]=str(obj);cmd[cmd.index(r['file'])]=str(gate/(name+'.cpp'))
        cmd.extend(defines)
        run(cmd,r['directory'],out/(name+'.log'));return obj
    socket='hw_layer/ports/esp32s3/native_ts_socket.cpp'
    owners={'tcp':'r75_startup_owner','sweep':'r77_trigger_owner','trigger':'r78_running_trigger','load':'r78_trigger_load_owner','dispatch':'r78_trigger_load_owner','capture':'r85_trigger_capture_owner','storage':'r89_storage_owner','storage-recovery':'r102_storage_recovery_owner','map':'r91_map_owner','sent-sensor':'r98_sent_sensor_owner','sent-pipeline':'r99_sent_pipeline_owner','sent-irq-registry':'r100_sent_irq_registry_owner','sent-dual-irq':'r101_sent_dual_irq_owner'}
    defines=[]
    if a.mode=='dispatch': defines.append('-DRUSEFI_DISPATCH_TIMESTAMP_AUDIT=1')
    if a.capture_handler_trace: defines.append('-DRUSEFI_CAPTURE_HANDLER_TRACE=1')
    if a.capture_same_core: defines.append('-DRUSEFI_CAPTURE_SAME_CORE_AUDIT=1')
    if a.capture_early_queue: defines.append('-DRUSEFI_CAPTURE_EARLY_QUEUE_AUDIT=1')
    owner=fixture(owners[a.mode],defines=defines); diag=fixture('native_diagnostics'); can=fixture('can_board_unavailable')
    extras=[diag,can,fixture('r77_ts_loopback',socket)]
    load=fixture('r78_trigger_tcp_load',socket) if a.mode in ('load','dispatch','capture') else None
    ld=rows[0][1][0].replace('g++','ld'); combined=out/'combined.o'
    run([ld,'-r','-o',combined,*[x[2] for x in rows],*extras],b,out/'reloc.log')
    raw=shlex.split(subprocess.check_output(['ninja','-t','commands','rusefi_esp32s3_runtime.elf'],cwd=sdk,text=True).splitlines()[-1])
    assert raw[:2]==[':','&&'] and raw[-2:]==['&&',':'],'unexpected SDK linker command'
    cmd=raw[2:-2];cmd.remove('esp-idf/main/libmain.a');i=cmd.index('-o');elf=out/'engine.elf';cmd[i+1]=str(elf)
    cmd[i:i]=[str(owner)]+([str(load)] if load else [])+[str(combined)]
    cmd=['-Wl,--Map='+str(out/'engine.map') if x.startswith('-Wl,--Map=') else x for x in cmd]
    (out/'link-command.json').write_text(json.dumps(cmd,indent=2)+'\n');run(cmd,sdk,out/'link.log')
    app=out/'engine.bin';merged=out/'merged.bin';esp=[sys.executable,'-m','esptool','--chip','esp32s3']
    run(esp+['elf2image','--flash_mode','dio','--flash_size','16MB','-o',app,elf],out,out/'image.log')
    partitions=sdk/'partition_table/partition-table.bin'
    if a.mode in ('storage','storage-recovery','map','sent-sensor','sent-pipeline','sent-irq-registry','sent-dual-irq'):
        partitions=out/'storage-partitions.bin'
        run([sys.executable,P(os.environ['IDF_PATH'])/'components/partition_table/gen_esp32part.py',gate/'r89_storage_partitions.csv',partitions],out,out/'partitions.log')
        assert app.stat().st_size<=1024*1024,'Fixture application exceeds partition'
    run(esp+['merge_bin','--flash_mode','dio','--flash_size','16MB','-o',merged,'0x0',sdk/'bootloader/bootloader.bin','0x8000',partitions,'0x10000',app],out,out/'merge.log')
    markers={'tcp':'NATIVE TS TCP PASS','sweep':'TRIGGER SWEEP COMPLETE','trigger':'RUNNING TRIGGER PASS','load':'TRIGGER TCP LOAD PASS','dispatch':'TRIGGER DISPATCH LOAD PASS','capture':'TRIGGER CAPTURE LOAD PASS','storage':'FULL STORAGE REBOOT PASS','storage-recovery':'STORAGE BACKUP RECOVERY PASS','map':'MAP SAMPLE PASS','sent-sensor':'SENT SENSOR PASS','sent-pipeline':'SENT PIPELINE PASS','sent-irq-registry':'SENT IRQ REGISTRY PASS','sent-dual-irq':'SENT DUAL IRQ PASS'}; marker=markers[a.mode]
    with (out/'emu.log').open('wb') as uart,(out/'emu-host.log').open('wb') as host:
        rc=subprocess.run([str(emu),'--chip','esp32s3','--firmware',str(merged),'--psram-size','8M','--net','user','--exit-on',marker],cwd=out,stdout=uart,stderr=host,timeout=120).returncode
    uart=(out/'emu.log').read_text(errors='replace'); assert rc==0 and marker in uart and 'Guru Meditation Error' not in uart and 'abort() was called' not in uart,'emulator failed'
    if a.mode=='storage-recovery': assert 'STORAGE BURN PASS' in uart and 'PRIMARY CRC FAULT INJECTED' in uart and 'Read valid configuration from flash!' in uart, 'Missing recovery evidence'
    if a.mode=='storage': assert 'STORAGE BURN PASS' in uart and 'Read valid configuration from flash!' in uart, 'Missing burn or original config reload'
    if a.mode=='sent-pipeline': assert re.search(r'SENT PIPELINE PASS \| TPS frames=21 pressure frames=12',uart),'Unexpected SENT frame count'
    if a.mode=='sent-irq-registry':
        for channel in (1,2):
            assert f'IRQ REGISTRY channel={channel} edges=216 decoded=22 published=22 loss=1' in uart, 'Unexpected IRQ registry result'
    if a.mode=='sent-dual-irq':
        for channel in (1,2):
            assert f'DUAL IRQ channel={channel} edges=216 decoded=22 published=22 loss=1' in uart, 'Unexpected dual IRQ result'
        assert re.search(r'SENT DUAL IRQ PASS \| overlap=[1-9][0-9]* isolated=1',uart), 'Missing overlap or channel isolation'
    if a.mode=='sweep': assert re.search(r'TRIGGER SWEEP COMPLETE \| pass=102 fail=0 skip=2',uart),'trigger sweep failure'
    if a.mode in ('load','dispatch','capture'): assert 'TELEMETRY PASS' in uart,'missing TCP regression'
    # A synchronized final RPM and a PASS marker do not erase a tooth error.
    # Keep historical sweep expectations separate from clean running scenarios.
    if a.mode in ('trigger','load','dispatch','capture'):
        tooth_errors = [line for line in uart.splitlines() if re.search(r'\bC(?:900[0-9]|901[12])\b', line)]
        if tooth_errors:
            (out/'timing-failure.json').write_text(json.dumps(dict(mode=a.mode, passed=False, tooth_errors=tooth_errors, elf_sha256=sha(elf), image_sha256=sha(merged), uart_sha256=sha(out/'emu.log')), indent=2)+'\n')
            raise RuntimeError('Unexpected trigger/scheduler diagnostic during running regression')
    result=dict(mode=a.mode,fixture_defines=defines,application=len(manifest),native=len(rows)-len(manifest),marker=marker,elf_sha256=sha(elf),image_sha256=sha(merged),uart_sha256=sha(out/'emu.log'),scope='Offline no-I/O fixture; not production')
    (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__': main()
