#!/usr/bin/env python3
"""Compile original rusEFI engine translation units using the native Xtensa compiler.
An object file is NOT a linked or executed module. This audit intentionally does
not replace missing functions with stubs. Nonzero exit means incomplete audit.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import re
import shlex
import subprocess

SOURCES = """controllers/actuators/ac_control.cpp
controllers/actuators/main_relay.cpp
controllers/algo/accel_enrichment.cpp
controllers/algo/engine.cpp
controllers/algo/engine2.cpp
controllers/algo/engine_cylinder.cpp
controllers/algo/event_registry.cpp
controllers/algo/fuel/dfco.cpp
controllers/algo/fuel/fuel_computer.cpp
controllers/algo/fuel/injector_model.cpp
controllers/algo/fuel_math.cpp
controllers/algo/ignition/ignition_state.cpp
controllers/algo/wall_fuel.cpp
controllers/engine_cycle/fuel_schedule.cpp
controllers/engine_cycle/prime_injection.cpp
controllers/engine_cycle/rpm_calculator.cpp
controllers/engine_cycle/spark_logic.cpp
controllers/gauges/speedometer.cpp
controllers/ignition_controller.cpp
controllers/limp_manager.cpp
controllers/math/closed_loop_fuel.cpp
controllers/math/engine_math.cpp
controllers/math/speed_density.cpp
controllers/math/throttle_model.cpp
controllers/modules/burst_knock/burst_knock.cpp
controllers/modules/engine_state_machine/engine_state_machine.cpp
controllers/modules/example_module/example_module.cpp
controllers/modules/fan_control/fan_control.cpp
controllers/modules/fuel_pump/fuel_pump.cpp
controllers/modules/gear_detector/gear_detector.cpp
controllers/modules/injector_deadtime_autotune/injector_deadtime_autotune.cpp
controllers/modules/map_averaging/map_averaging.cpp
controllers/modules/sd_log_trigger/sd_log_trigger.cpp
controllers/modules/tachometer/tachometer.cpp
controllers/modules/trip_odometer/trip_odometer.cpp
controllers/modules/wot_enrichment/wot_enrichment.cpp
controllers/sensors/sensor_checker.cpp
controllers/system/timer/event_queue.cpp
controllers/system/timer/single_timer_executor.cpp
controllers/system/timer/trigger_scheduler.cpp
controllers/trigger/trigger_central.cpp
controllers/trigger/trigger_decoder.cpp
controllers/trigger/trigger_simulator.cpp""".splitlines()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('compile_commands', type=Path)
    ap.add_argument('--output', required=True, type=Path)
    ap.add_argument('--jobs', type=int, default=4)
    args = ap.parse_args()
    runtime = Path(__file__).resolve().parent
    firmware = runtime.parents[1] / 'firmware'
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    entry = next(x for x in json.loads(args.compile_commands.read_text())
                 if Path(x['file']).resolve() == runtime / 'main/runtime.cpp')
    command = shlex.split(entry['command'])
    i = command.index('-o')
    del command[i:i+2]
    command.remove('-c')
    command.remove(entry['file'])
    command += ['-fmax-errors=50', '-fdiagnostics-color=never']
    for d in ('controllers', 'util', 'hw_layer', 'init', 'console', 'ext_algo', 'development'):
        command.append('-I'+str(firmware/d))
        for p in sorted((firmware/d).rglob('*')):
            if p.is_dir() and any(p.glob('*.h')) and 'ports' not in p.parts and 'boards' not in p.parts:
                command.append('-I'+str(p))
    for p in sorted((firmware/'libfirmware/util/include').rglob('*')):
        if p.is_dir():
            command.append('-I'+str(p))
    command.insert(1, '-I'+str(runtime/'main/generated_proteus_f7'))
    command += ['-I'+str(firmware/'config/boards'), '-I'+str(firmware/'hw_layer/ports/esp32s3'),
                '-I'+str(firmware/'live_data_generated'), '-DEFI_SIGNAL_EXECUTOR_ONE_TIMER=1',
                '-DEFI_ENGINE_CONTROL=1', '-DEFI_SHAFT_POSITION_INPUT=1',
                '-include', str(runtime/'engine_compile_pch.h')]
    if any(x in command for x in ('-DEFI_PROD_CODE=1','-DEFI_UNIT_TEST=1','-DEFI_SIMULATOR=1')):
        raise RuntimeError('Expected the separate runtime foundation compile flags')

    def build(source):
        obj = out/(source.replace('/', '__')+'.o')
        log = obj.with_suffix('.log')
        obj.unlink(missing_ok=True)
        path = firmware/source
        p = subprocess.run(command+['-c','-o',str(obj),str(path)], cwd=entry['directory'],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
        log.write_text(p.stdout)
        ok = p.returncode == 0 and obj.is_file()
        result = {'source':source, 'object_compiled':ok, 'linked':False, 'executed':False,
                  'source_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),
                  'errors':[l for l in p.stdout.splitlines() if re.search(r'\b(?:fatal )?error:',l)]}
        if ok:
            result['object_bytes']=obj.stat().st_size
            result['object_sha256']=hashlib.sha256(obj.read_bytes()).hexdigest()
        return result

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        results = list(pool.map(build, SOURCES))
    passed = sum(r['object_compiled'] for r in results)
    report = {'scope':'compile-only, engine control and shaft position enabled; production and unported features not enabled',
              'compiled':passed,'total':len(results),'sources':results}
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'ENGINE OBJECT AUDIT: {passed}/{len(results)} compiled; no linkage or execution asserted')
    for r in results:
        if not r['object_compiled']:
            print(r['source'],r['errors'][0] if r['errors'] else 'compiler failed')
    return 0 if passed==len(results) else 1

if __name__ == '__main__':
    raise SystemExit(main())
