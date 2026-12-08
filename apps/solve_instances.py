import csv
import subprocess
import sys
from pathlib import Path

solvers = ["greedy", "greedy_reduced", "peo_greedy", "interval_sweep", "dmds", "tree_dp", "ilp"]

# paths
ROOT = Path(__file__).resolve().parent.parent
results_dir = ROOT / "results" / "tuning"
trace_dir = ROOT / "results" / "tuning" / "traces"
results_dir.mkdir(parents=True, exist_ok=True)
sol_dir = results_dir / "solutions"
sol_dir.mkdir(parents=True, exist_ok=True)
results_path = results_dir / "results.csv"

out_dir_l = ROOT / "instances" / "tuning" / "large"
out_dir_s = ROOT / "instances" / "tuning" / "small"

trace_dir.mkdir(parents=True, exist_ok=True)

solve_exe = ROOT / "cmake-build-release-mingw" / "solve.exe"

# instance CSV
HEADER = ["instance", "class", "family", "n", "m", "omega", "seed", "solver", "status",
          "solver_params", "repetition", "size", "runtime_s", "peak_mem_mb", "checker_result",
          "lower_bound", "git_commit"]
manifest_path = ROOT / "instances" / "tuning" / "manifest.csv"

seeds = [10, 20, 30]

already_solved = 0
solved = 0

hard_limit = 120

if len(sys.argv) < 2 or sys.argv[1] not in ("0", "1", "2"):
    sys.exit("usage: solve_instances.py 0|1|2 [dmds seed for batch 2]")
config = sys.argv[1]
config_seed = int(sys.argv[2]) if config == "2" else None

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
        options += ["--max-bag", "14"]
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
    # skip dmds and ilp
    if config == "0" and (solver == "dmds" or solver == "ilp"): continue
    # ilp
    if config == "1" and (solver != "ilp"): continue
    # run only a certain seed of dmds
    if config == "2" and (solver != "dmds" or seed != config_seed): continue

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
        sys.exit(f"unexpected output from solve for {name} ({solver}): "
                 f"{result.stdout.strip()} {result.stderr.strip()}")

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