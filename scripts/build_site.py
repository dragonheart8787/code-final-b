#!/usr/bin/env python3
"""Assemble the static web site.

    python scripts/build_site.py --wasm <dir with elevate.js and elevate.wasm> --out <dir>

Copies web/site, the WebAssembly module and the committed experiment results.
"""
import argparse
import json
import os
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
DATA = {
    "experiments/results/main/summary.json": "main_summary.json",
    "experiments/results/main/comparison.csv": "comparison.csv",
    "experiments/results/load_sweep/load_sweep.csv": "load_sweep.csv",
}


def commit():
    if os.environ.get("GITHUB_SHA"):
        return os.environ["GITHUB_SHA"][:7]
    result = subprocess.run(["git", "describe", "--always", "--dirty", "--exclude=*"], cwd=ROOT,
                            capture_output=True, text=True)
    return result.stdout.strip() or "unknown"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--wasm", required=True, type=pathlib.Path)
    parser.add_argument("--out", required=True, type=pathlib.Path)
    options = parser.parse_args()

    out = options.out
    if out.exists() and any(out.iterdir()) and not (out / "data" / "build.json").exists():
        print(f"{out} is not empty and was not produced by this script", file=sys.stderr)
        return 1
    (out / "data").mkdir(parents=True, exist_ok=True)
    for source in sorted((ROOT / "web" / "site").iterdir()):
        shutil.copyfile(source, out / source.name)
    for name in ("elevate.js", "elevate.wasm"):
        shutil.copyfile(options.wasm / name, out / name)
    for source, name in DATA.items():
        shutil.copyfile(ROOT / source, out / "data" / name)
    (out / "data" / "build.json").write_text(json.dumps({"commit": commit()}), encoding="utf-8")
    print(f"site written to {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
