#!/usr/bin/env python3
"""Reproduce every experiment in docs/BENCHMARK_REPORT.md.

    python scripts/run_experiments.py <path to elevate_cli> [--out experiments/results]

Configure and build right before running: the commit recorded in the output is
the one seen by CMake at configure time.
"""
import argparse
import csv
import pathlib
import subprocess
import sys

SEEDS = ["--seed", "4000", "--runs", "30"]  # pre-registered test seeds
TICKS = ["--ticks", "10000"]


def run(cli, args):
    print(">", " ".join(args), flush=True)
    subprocess.run([cli, *args], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def load_sweep(cli, out):
    """Same comparison at increasing arrival rates (teacher traffic = 100 %)."""
    rows = []
    header = None
    for percent in (10, 25, 40, 55, 70, 85, 100):
        part = out / "load_sweep" / f"p{percent}"
        run(cli, ["bench", "--scenarios", "normal", "--set", f"arrivalPercent={percent}",
                  "--seed", "4000", "--runs", "10", *TICKS, "--out", str(part)])
        with open(part / "summary.csv", newline="") as handle:
            reader = csv.reader(handle)
            header = next(reader)
            rows += [[str(percent), *row] for row in reader
                     if row[2] in ("mean_wait_with_pending", "p95_wait", "completed_trips",
                                   "total_usage", "rejected")]
        for name in ("runs.csv", "summary.csv", "comparison.csv", "summary.json"):
            (part / name).unlink()
        part.rmdir()
    with open(out / "load_sweep" / "load_sweep.csv", "w", newline="") as handle:
        writer = csv.writer(handle, lineterminator="\n")
        writer.writerow(["arrival_percent", *header])
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cli")
    parser.add_argument("--out", default="experiments/results")
    options = parser.parse_args()
    cli = str(pathlib.Path(options.cli).resolve())
    out = pathlib.Path(options.out)
    out.mkdir(parents=True, exist_ok=True)

    run(cli, ["bench", "--scenarios", "all", *SEEDS, *TICKS, "--out", str(out / "main")])
    run(cli, ["bench", "--scenarios", "normal,morning,overload", *SEEDS, *TICKS,
              "--drain", "20000", "--out", str(out / "drain")])
    load_sweep(cli, out)
    run(cli, ["optimize", "--algorithm", "cost", "--scenarios", "normal,low,lunch",
              "--candidates", "120", "--rounds", "2", "--ticks", "5000",
              "--out", str(out / "optimize_cost")])
    print("done")


if __name__ == "__main__":
    sys.exit(main())
