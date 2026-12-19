"""Rebuild and check CircuitSim using Python 3.11+, G++ and the public fixtures."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent
DATA = ROOT / "数据"
FLAGS = ["-O2", "-std=c++20", "-march=native", "-fopenmp"]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def build(stage, sources, name, extra=()):
    exe = stage / (name + (".exe" if os.name == "nt" else ""))
    subprocess.run(["g++", *FLAGS, *extra, *sources, "-o", str(exe)],
                   check=True, cwd=stage)
    return exe


def run(exe, i):
    name = f"inputs/input_{i:02d}.txt"
    expected = (DATA / f"expected/expected_{i:02d}.txt").read_bytes()
    proc = subprocess.run([str(exe), name], cwd=DATA, timeout=60,
                          capture_output=True, check=True)
    if proc.stdout.replace(b"\r\n", b"\n") != expected.replace(b"\r\n", b"\n"):
        raise RuntimeError(f"{name} {exe.stem} output mismatch")
    marker = b"simulate_ms="
    times = [float(line[len(marker):]) for line in proc.stderr.splitlines()
             if line.startswith(marker)]
    if len(times) != 1:
        raise RuntimeError("Expected a single grader timer")
    return times[0]


def execute(args, stage):
    src = (ROOT / args.source).resolve()
    shutil.copyfile(src, stage / "solution.cpp")
    shutil.copyfile(DATA / "grader.cpp", stage / "grader.cpp")
    for name in ("trace.cpp", "differential.cpp", "scalar.hpp"):
        shutil.copyfile(ROOT / "tests" / name, stage / name)
    if not (args.public or args.control or args.baseline):
        trace = build(stage, ["trace.cpp"], "trace")
        actual = subprocess.check_output([str(trace)], cwd=ROOT, text=True)
        if actual.splitlines() != (ROOT / "results/feedback.csv").read_text().splitlines():
            raise RuntimeError("Feedback trace changed")
        print("PASS feedback.csv (16 cycles)")
        for name, flag in [("default", []), ("portable", ["-DSIM_PORTABLE"])]:
            diff = build(stage, ["differential.cpp", "solution.cpp"], name, flag)
            print(name, flush=True)
            subprocess.run([str(diff)], cwd=ROOT, check=True)
        return
    sources = ["grader.cpp", "solution.cpp"]
    engines = {"candidate": build(stage, sources, "candidate")}
    cases = range(1, 10)
    repeats = 1
    if args.control:
        engines["control"] = build(stage, sources, "control", ["-DSIM_SPILL_ALL"])
        cases = [1, 4, 7]
        repeats = 2
    if args.baseline:
        engines["reference"] = args.baseline.resolve(strict=True)
        repeats = 3
    report = dict(sha256=sha(src), flags=FLAGS, threads=args.threads,
                  units="ms", rows=[])
    if args.control:
        report["control_flag"] = "-DSIM_SPILL_ALL"
    if args.baseline:
        report["baseline_sha256"] = sha(engines["reference"])
    for pos, i in enumerate(cases):
        row = {"id": i, "order": [], **{key: [] for key in engines}}
        for k in range(repeats):
            order = list(engines)
            if (pos+k) % 2 == 0:
                order.reverse()
            for key in order:
                ms = run(engines[key], i)
                row[key].append(ms)
                row["order"].append(key)
                print(f"{i:02d} PASS {key:10s} {ms:.3f} ms", flush=True)
        row["pass"] = True
        if len(engines) == 2:
            row["speedup"] = (statistics.median(row[list(engines)[1]]) /
                              max(statistics.median(row["candidate"]), 0.001))
        report["rows"].append(row)
        if args.report:
            args.report.write_text(json.dumps(report, indent=2)+"\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--control", action="store_true", help="Compare register allocation on/off")
    mode.add_argument("--public", action="store_true", help="Check all nine public fixtures once")
    mode.add_argument("--baseline", type=Path, help="Path to your compatible trusted baseline executable")
    parser.add_argument("--threads", type=int, default=min(12, os.cpu_count() or 1))
    parser.add_argument("--report", type=Path, help="Write JSON benchmark data to a new file")
    parser.add_argument("--source", default="solution.cpp")
    args = parser.parse_args()
    if args.report and args.report.exists():
        parser.error("Choose a new report path")
    if args.threads < 1:
        parser.error("Thread count must be positive")
    os.environ["OMP_NUM_THREADS"] = str(args.threads)
    with tempfile.TemporaryDirectory(prefix="circuitsim_") as folder:
        execute(args, Path(folder))
