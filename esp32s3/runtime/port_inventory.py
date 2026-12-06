#!/usr/bin/env python3
"""Track every upstream translation unit without equating compilation with behavior.
Include optional, board-specific and generated files so none disappear silently.
This is an inventory, not a completion percentage or an execution test.
"""
import argparse
import collections
import json
from pathlib import Path


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[2])
    ap.add_argument('--runtime', required=True, type=Path, help='runtime compile_commands.json')
    ap.add_argument('--bench', type=Path, help='bench compile_commands.json')
    ap.add_argument('--output', required=True, type=Path)
    a = ap.parse_args()
    firmware = (a.root / 'firmware').resolve()
    def entries(path):
        found = set()
        if path:
            for item in json.loads(path.read_text()):
                source = (Path(item['directory']) / item['file']).resolve()
                if source.is_relative_to(firmware):
                    found.add(source.relative_to(firmware).as_posix())
        return found
    runtime, bench = entries(a.runtime), entries(a.bench)
    inventory = []
    for source in sorted(firmware.rglob('*')):
        if not source.is_file() or source.suffix not in {'.cpp', '.c', '.cc', '.S', '.s'}:
            continue
        path = source.relative_to(firmware).as_posix()
        if path.split('/')[0] not in {'controllers', 'init', 'console', 'util', 'hw_layer', 'ext_algo', 'development'} and path not in {'main.cpp','rusefi.cpp'}:
            continue
        inventory.append({'source': path, 'runtime_compile_input': path in runtime,
                          'bench_compile_input': path in bench, 'functional_status': 'not assessed'})
    groups = collections.defaultdict(lambda: [0, 0, 0])
    for item in inventory:
        parts = item['source'].split('/')
        group = '/'.join(parts[:2]) if parts[0] == 'controllers' else parts[0]
        counts = groups[group]
        counts[0] += 1
        counts[1] += item['runtime_compile_input']
        counts[2] += item['bench_compile_input']
    missing = [s for s in ('ext/lua/lapi.c', 'ext/lua/lua.h') if not (firmware / s).exists()]
    result = {'scope': 'all application translation units, including optional and alternate-platform files; build input membership only',
              'missing_dependency_files': missing,
              'groups': {k: {'present': v[0], 'runtime': v[1], 'bench': v[2]} for k,v in sorted(groups.items())},
              'sources': inventory}
    a.output.write_text(json.dumps(result, indent=2)+'\n')
    print(json.dumps(result['groups'], indent=2))
    print(f'{len(inventory)} source files tracked; missing dependency files: {missing}')


if __name__ == '__main__':
    main()
