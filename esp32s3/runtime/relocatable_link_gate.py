#!/usr/bin/env python3
"""Combine audited native objects, selecting upstream's full Lua lookup variant.

This is a relocatable link gate, not a firmware link or execution test.
Do not pass objects from differing configurations or test fixtures.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

ALTERNATES = {
    "lua__value_lookup_stubs.cpp.o": "Reduced-flash alternative; lua.mk selects it only when EFI_LUA_LOOKUP=FALSE",
    "lua__generated__value_lookup_generated.cpp.o": "Legacy generated lookup; lua.mk selects value_lookup.cpp and value_lookup_table_generated.cpp instead",
}
FULL_LOOKUP = {
    "lua__value_lookup.cpp.o",
    "lua__generated__value_lookup_table_generated.cpp.o",
    "lua__generated__output_lookup_generated.cpp.o",
}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--ld", required=True, type=Path)
    p.add_argument("--nm", required=True, type=Path)
    p.add_argument("--controller-objects", required=True, type=Path)
    p.add_argument("--support-objects", type=Path)
    p.add_argument("--output", required=True, type=Path)
    a = p.parse_args()
    out = a.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    objects = {}
    for obj in sorted(a.controller_objects.glob("*.o")):
        name = obj.name.removeprefix("controllers__")
        if name in objects:
            raise RuntimeError(f"Duplicate controller object: {name}")
        objects[name] = obj.resolve()
    if not FULL_LOOKUP <= objects.keys():
        raise RuntimeError(f"Missing full lookup implementation: {FULL_LOOKUP - objects.keys()}")
    excluded = {name: reason for name, reason in ALTERNATES.items() if name in objects}
    for name in excluded:
        del objects[name]
    controller_count = len(objects)
    support_count = 0
    if a.support_objects:
        for obj in sorted(a.support_objects.glob("*.o")):
            name = "support__" + obj.name
            if name in objects:
                raise RuntimeError(f"Duplicate support object: {name}")
            objects[name] = obj.resolve()
            support_count += 1
    image = out / "controllers-relocatable.o"
    image.unlink(missing_ok=True)
    result = subprocess.run([str(a.ld), "-r", "-o", str(image), *map(str, objects.values())],
                            capture_output=True, text=True)
    (out / "link.log").write_text(result.stdout + result.stderr)
    report = {"scope": "Relocatable link only; undefined symbols are permitted. Not bootable.",
              "selected_controller_objects": controller_count, "support_objects": support_count,
              "excluded_alternate_implementations": excluded, "returncode": result.returncode,
              "inputs": {name: hashlib.sha256(path.read_bytes()).hexdigest() for name, path in objects.items()}}
    if result.returncode == 0:
        symbols = subprocess.check_output([str(a.nm), "-u", "-C", str(image)], text=True)
        (out / "unresolved.txt").write_text(symbols)
        report.update(combined_bytes=image.stat().st_size, combined_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),
                      unresolved_strong=sum(line.strip().startswith("U ") for line in symbols.splitlines()),
                      unresolved_weak=sum(line.strip().startswith("w ") for line in symbols.splitlines()))
    (out / "report.json").write_text(json.dumps(report, indent=2) + "\n")
    print(json.dumps({key: value for key, value in report.items() if key != "inputs"}, indent=2))
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())
