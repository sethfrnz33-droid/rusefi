#!/usr/bin/env python3
"""Replay the configured all-module compile database, retain every failure.
Requires RUSEFI_ALL_MODULES=ON. Object compilation is not linkage or execution.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import shlex
import subprocess

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("compile_commands", type=Path)
    p.add_argument("--output", required=True, type=Path)
    p.add_argument("--jobs", type=int, default=4)
    a = p.parse_args()
    root = Path(__file__).resolve().parents[2] / "firmware/controllers"
    expected = {f.resolve() for f in root.rglob("*")
                if f.is_file() and f.suffix in {".cpp", ".cc", ".c"}}
    selected = {}
    for row in json.loads(a.compile_commands.read_text()):
        command = row.get("arguments") or shlex.split(row["command"])
        if not any("rusefi_all_modules.dir" in x for x in command):
            continue
        source = (Path(row["directory"]) / row["file"]).resolve()
        if source in selected:
            raise RuntimeError(f"Duplicate entry: {source}")
        selected[source] = (row, command)
    if set(selected) != expected:
        raise RuntimeError(f"Target source mismatch: {len(selected)} of {len(expected)}; "
                           f"missing={sorted(map(str, expected-set(selected)))}")
    out = a.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    def compile_one(source):
        row, command = selected[source]
        cmd = list(command)
        name = str(source.relative_to(root)).replace("/", "__")
        obj = out / (name + ".o")
        obj.unlink(missing_ok=True)
        index = cmd.index("-o")
        cmd[index+1] = str(obj)
        result = subprocess.run(cmd, cwd=row["directory"], stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True, errors="replace")
        (out / (name + ".log")).write_text(result.stdout)
        return {"source": str(source.relative_to(root)), "compiled":
                result.returncode == 0 and obj.is_file(),
                "errors": [line for line in result.stdout.splitlines() if "error:" in line]}
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        results = list(pool.map(compile_one, sorted(expected)))
    passed = sum(r["compiled"] for r in results)
    (out / "report.json").write_text(json.dumps({"compiled": passed, "total": len(results),
              "scope": "object-only; no functional coverage asserted", "sources": results}, indent=2)+"\n")
    print(f"{passed}/{len(results)} compiled")
    return int(passed != len(results))

if __name__ == "__main__":
    raise SystemExit(main())
