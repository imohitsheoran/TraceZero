#!/usr/bin/env python3
"""Compare TraceZero's class header counts with javap -v for compiled fixtures."""
import re
import subprocess
import sys
from pathlib import Path

def main() -> int:
    if len(sys.argv) != 3:
        print("usage: jvm-javap-differential.py INSPECTOR CLASS_FILE", file=sys.stderr)
        return 2
    inspector, class_file = sys.argv[1:]
    path = Path(class_file).resolve()
    parsed = subprocess.run([inspector, str(path)], check=True, text=True, capture_output=True).stdout
    values = {k: int(v) for k, v in re.findall(r"(minor|major|interfaces|fields|methods|cp)=(\d+)", parsed)}
    javap = subprocess.run(["javap", "-v", "-p", "-classpath", str(path.parent), path.stem],
                           check=True, text=True, capture_output=True).stdout
    version = re.search(r"minor version: (\d+)\s+major version: (\d+)", javap)
    counts = re.search(r"interfaces: (\d+), fields: (\d+), methods: (\d+)", javap)
    if not version or not counts:
        print(f"javap output did not contain class header summary: {path}", file=sys.stderr)
        return 1
    expected = {
        "minor": int(version.group(1)), "major": int(version.group(2)),
        "interfaces": int(counts.group(1)), "fields": int(counts.group(2)),
        "methods": int(counts.group(3)),
    }
    mismatches = {key: (values.get(key), value) for key, value in expected.items()
                  if values.get(key) != value}
    if mismatches:
        print(f"differential mismatch for {path}: {mismatches}", file=sys.stderr)
        return 1
    print(f"javap differential passed: {path.name} {expected}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
