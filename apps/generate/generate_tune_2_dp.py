import csv
import shutil
import subprocess
import sys
from pathlib import Path

# seeds
tune2_seeds = [16,17,18,19,20]

# generator parameters
n_values = [1000, 1250, 1500]
k_values = [1, 2, 3, 4, 5]
r_values = []

generators = ["chordal", "interval"]

# paths
ROOT = Path(__file__).resolve().parent.parent.parent
generate_exe = ROOT / "cmake-build-release-mingw" / "generate.exe"
generate_tune_2.py = ROOT / "instances" / "tuning2" / "dp_tune"
out_dir_l = out_dir / "large"
out_dir_l.mkdir(parents=True, exist_ok=True)
out_dir_s = out_dir / "small"
out_dir_s.mkdir(parents=True, exist_ok=True)

# CSV
HEADER = ["name", "class", "generator", "n", "m", "param", "seed", "omega", "git_commit"]
manifest_path = out_dir / "manifest.csv"

# map to store rows
rows = {}
# open old manifest if it exists and add its rows
if manifest_path.exists():
    with open(manifest_path, newline="") as f:
        for r in csv.reader(f):
            if r and r[0] != "name":
                rows[r[0]] = r

generated = 0
already_present = 0
large_files = 0

def instance_name(gen, n_val, param_name, param_val, seed_val):
    return f"{gen}_n{n_val}_{param_name}{param_val}_s{seed_val}.gr"

# compile instance info
jobs, skipped = [], []
for generator in generators:
    param_values = k_values if generator == "chordal" else r_values
    p_name = "k" if generator == "chordal" else "r"
    for n in n_values:
        for param in param_values:
            for seed in tune2_seeds:
                if generator == "chordal" and param > n:
                    skipped.append(instance_name(generator, n, "k", param, seed))
                    continue
                jobs.append((generator, n, p_name, param, seed))

# run the generator
for i, (generator, n, p_name, param, seed) in enumerate(jobs, start=1):
    name = instance_name(generator, n, p_name, param, seed)
    print(f"[{i}/{len(jobs)}] {name}", flush=True)

    # skip existing ones
    if (out_dir_s / name).exists() or (out_dir_l / name).exists():
        already_present += 1
        continue

    # call generator
    target = out_dir_l / name
    result = subprocess.run(
        [str(generate_exe), generator, str(n), str(param), "--seed", str(seed), "--path", str(target)],
        capture_output=True, text=True
    )

    # error
    if result.returncode != 0:
        sys.exit(f"generate failed for {name}: {result.stderr.strip()}")
    row = result.stdout.strip()

    # separate small from large files (large is bigger than 1 mb)
    size_mb = target.stat().st_size / 1_000_000
    if size_mb < 1:
        shutil.move(target, out_dir_s / name)
    else:
        large_files += 1

    #add entry to the CSV
    fields = row.split(",")
    if len(fields) != len(HEADER):
        sys.exit(f"unexpected row from generate: {row}")
    rows[fields[0]] = fields
    generated += 1

    # load rows in the CSV
    with open(manifest_path, "w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(HEADER)
        # add all rows to the CSV (overwrite)
        for row_name in sorted(rows):
            writer.writerow(rows[row_name])

print()
print(f"generated:       {generated}")
print(f"already present: {already_present}")
print(f"skipped (k > n): {len(skipped)}")
print(f"new large files: {large_files}")
print(f"manifest rows:   {len(rows)}")