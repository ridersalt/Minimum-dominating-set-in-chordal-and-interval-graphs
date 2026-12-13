from pathlib import Path
import pandas as pd
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent.parent
res_csv = ROOT / "results" / "tuning2" / "dp_tune" / "results.csv"
inst_csv = ROOT / "instances" / "tuning2" / "dp_tune"  / "manifest.csv"
base = pd.read_csv(res_csv)
fig_dir = ROOT / "figures"
fig_dir.mkdir(exist_ok=True)
img_dir = fig_dir / "img"
img_dir.mkdir(exist_ok=True)
pdf_dir = fig_dir / "pdf"
pdf_dir.mkdir(exist_ok=True)

COLORS = {
    "ilp":            "#0072B2",
    "tree_dp":        "#E69F00",
    "greedy":         "#009E73",
    "greedy_reduced": "#D55E00",
    "peo_greedy":     "#CC79A7",
    "interval_sweep": "#56B4E9",
    "dmds":           "#882255",
}

# optimum
opt = (base[base["solver"] == "ilp"].groupby("instance")["size"].min().rename("optimum"))
data = base.merge(opt, on="instance")

figure, (ax_t, ax_m) = plt.subplots(1, 2, figsize=(10, 4), sharex=True, layout="constrained")
for ax, col, label in [(ax_t, "runtime_s", "runtime [s]"), (ax_m, "peak_mem_mb", "peak memory [MB]")]:
    for solver in ["tree_dp", "ilp"]:
        # crete a table with value instance, omega and median
        s = (base[(base["solver"] == solver) & (base["status"] == "set_solved")].groupby("instance").agg(omega=("omega", "first"), value=(col, "median")))
        # create a table by omega
        med = s.groupby("omega")["value"].median()

        # add all runs as transparent
        ax.scatter(s["omega"], s["value"], s=8, alpha=0.4, color=COLORS[solver])

        # add median as solid with lines
        ax.plot(med.index, med.values, marker="o", ms=3, color=COLORS[solver], label=solver)

    # axes setup
    ax.set_yscale("log")
    ax.set_xlabel("omega (clique number)")
    ax.set_ylabel(label)

    # mark oom entries
    oom = data[(data["solver"] == "tree_dp") & (data["status"] == "oom")]
    oom_omega = oom.groupby("instance")["omega"].first()
    top = ax.get_ylim()[1]
    ax.scatter(oom_omega, [top] * len(oom_omega), marker="x", color=COLORS["tree_dp"], clip_on=False, label="tree_dp: bag cap exceeded")
    ax.set_ylim(top=top)

ax_t.legend(fontsize=8, frameon=False, loc="upper left")



figure.savefig(pdf_dir / "dp_tune.pdf")
figure.savefig(img_dir / "dp_tune.png", dpi=300)
plt.close(figure)

