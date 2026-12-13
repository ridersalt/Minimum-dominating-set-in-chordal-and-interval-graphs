import csv
import subprocess
import sys
from pathlib import Path

solvers = ["interval_sweep", "dmds", "ilp", "greedy_reduced"]

# paths
ROOT = Path(__file__).resolve().parent.parent.parent
results_dir = ROOT / "results" / "tuning2" / "dmds_tune"
results_dir.mkdir(parents=True, exist_ok=True)
trace_dir = results_dir / "traces"
trace_dir.mkdir(parents=True, exist_ok=True)
sol_dir = results_dir / "solutions"
sol_dir.mkdir(parents=True, exist_ok=True)
results_path = results_dir / "results.csv"

out_dir = ROOT / "instances" / "tuning2" / "dmds_tune"
out_dir_l = out_dir / "large"
out_dir_s = out_dir / "small"

solve_exe = ROOT / "cmake-build-release-mingw" / "solve.exe"

# instance CSV
HEADER = ["instance", "class", "family", "n", "m", "omega", "seed", "solver", "status",
          "solver_params", "repetition", "size", "runtime_s", "peak_mem_mb", "checker_result",
          "lower_bound", "git_commit"]
manifest_path = out_dir / "manifest.csv"

already_solved = 0
solved = 0

seeds = [10, 20, 30]

hard_limit = 300

def append_row(entry):
    new = not results_path.exists()
    with open(results_path, "a", newline="") as file:
        writer = csv.writer(file)
        if new:
            writer.writerow(HEADER)
        writer.writerow(entry)

def solve_args(solver_name, instance_p, rep, seed_v, sol_p, trace_p):
    options = [str(solve_exe), solver_name, str(instance_p), "--repetition", str(rep), "--solution", str(sol_p)]
    if solver_name == "tree_dp":
        options += ["--max-bag", "16"]
    if solver_name == "ilp":
        options += ["--time-limit", "60", "--seed", "1"]
    if solver_name == "dmds":
        options += ["--time-limit", "30", "--seed", str(seed_v), "--trace", str(trace_p)]
    return options

# load instances
with open(manifest_path, newline="") as f:
    manifest = {r["name"]: r for r in csv.DictReader(f)}
    instances = [(name, r["class"]) for name, r in manifest.items()]

jobs = []
for instance in instances:
    name = instance[0]

    # instance path
    if (out_dir_s / name).exists():
        instance_path = out_dir_s / name
    else:
        instance_path = out_dir_l / name

    for solver in solvers:
        # skip non interval instances for the sweep
        if instance[1] == "chordal" and solver == "interval_sweep":
            continue
        if instance[1] == "interval" and solver == "ilp":
            continue

        for repetition in [0,1,2]:
            jobs.append((name, solver, repetition + 1, seeds[repetition], instance_path))

# detect already solved
done = set()
if results_path.exists():
    with open(results_path, newline="") as f:
        for r in csv.DictReader(f):
            done.add((r["instance"], r["solver"], r["repetition"], r["seed"]))

for i, (name, solver, repetition, seed, path) in enumerate(jobs, start=1):
    csv_seed = seed if solver == "dmds" else "1"

    print(f"[{i}/{len(jobs)}] {name}", flush=True)

    # skip already solved
    if (name, solver, str(repetition), str(csv_seed)) in done:
        already_solved += 1
        continue

    sol_path = sol_dir / f"{Path(name).stem}_{solver}_rep{repetition}_seed{csv_seed}.sol"
    trace_path = trace_dir / f"{Path(name).stem}_seed{seed}.csv"
    args = solve_args(solver, path, repetition, seed, sol_path, trace_path)

    # call solver
    try:
        result = subprocess.run(args, capture_output=True, text=True, timeout=hard_limit)
    except subprocess.TimeoutExpired:
        m = manifest[name]
        p = "k" if m["class"] == "chordal" else "r"
        family = f'{m["generator"]}_gen;n={m["n"]};{p}={m["param"]};seed={m["seed"]}'
        append_row([name, m["class"], family, m["n"], m["m"], m["omega"], csv_seed, solver,
                    "timeout", "", str(repetition), "", str(hard_limit), "", "not checked", "", ""])
        sol_path.unlink(missing_ok=True)
        continue

    # error
    fields = result.stdout.strip().split(",")
    if len(fields) != len(HEADER):
        m = manifest[name]
        p = "k" if m["class"] == "chordal" else "r"
        family = f'{m["generator"]}_gen;n={m["n"]};{p}={m["param"]};seed={m["seed"]}'
        append_row([name, m["class"], family, m["n"], m["m"], m["omega"], csv_seed, solver,
                    "error", "", str(repetition), "", "", "", "not checked", "", ""])
        print(f"  solve gave no row: {result.stderr.strip()}", flush=True)
        continue

    # correct error rows
    if fields[HEADER.index("status")] == "error":
        fields[HEADER.index("seed")] = str(csv_seed)
        fields[HEADER.index("repetition")] = str(repetition)

    append_row(fields)

    # check failed
    if fields[HEADER.index("checker_result")] == "false":
        sys.exit(f"checker rejected the set of {solver} on {name}")
    solved += 1

print()
print(f"solved:         {solved}")
print(f"already solved: {already_solved}")