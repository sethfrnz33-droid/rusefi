#!/usr/bin/env python3
"""Syntax-only upstream Engine header probe; not engine construction or linkage."""
import argparse
import json
import shlex
import subprocess
from pathlib import Path

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("compile_commands", type=Path)
args = ap.parse_args()
runtime = Path(__file__).resolve().parent
f = runtime.parents[1] / "firmware"
x = next(x for x in json.loads(args.compile_commands.read_text())
         if x["file"].replace("\\", "/").endswith("/runtime/main/runtime.cpp"))
a = shlex.split(x["command"])
i = a.index("-o")
a = a[:i] + a[i+2:]
a.remove("-c")
a.remove(x["file"])
a += ["-fsyntax-only", "-fmax-errors=30", "-fdiagnostics-color=never"]
for d in ["controllers", "util", "hw_layer", "init", "console", "ext_algo"]:
    a.append("-I" + str(f / d))
    for p in sorted((f / d).rglob("*")):
        if p.is_dir() and any(p.glob("*.h")) and "ports" not in p.parts and "boards" not in p.parts:
            a.append("-I" + str(p))
for p in sorted((f / "libfirmware/util/include").rglob("*")):
    if p.is_dir():
        a.append("-I" + str(p))
a.insert(1, "-I" + str(runtime / "main/generated_proteus_f7"))
a += ["-I" + str(f / "hw_layer/ports/esp32s3"),
      "-I" + str(f / "live_data_generated"), str(runtime / "engine_header_probe.cpp")]
subprocess.run(a, cwd=x["directory"], check=True)
print("ENGINE HEADER SYNTAX PASS (declaration-only, no engine instance)")
