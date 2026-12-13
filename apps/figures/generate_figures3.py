from pathlib import Path
import numpy as np
import glob, os
import pandas as pd
import matplotlib.pyplot as plt
from matplotlib.ticker import MaxNLocator

ROOT = Path(__file__).resolve().parent.parent.parent
res_csv = ROOT / "results" / "tuning" / "results.csv"
inst_csv = ROOT / "instances" / "tuning" / "manifest.csv"
base = pd.read_csv(res_csv)
fig_dir = ROOT / "figures"
fig_dir.mkdir(exist_ok=True)
img_dir = fig_dir / "img"
img_dir.mkdir(exist_ok=True)
pdf_dir = fig_dir / "pdf"
pdf_dir.mkdir(exist_ok=True)

# # solver plots
# interval_sweep = data[data["solver"] == "interval_sweep"]
# greedy_r = data[data["solver"] == "greedy_reduced"]
# peo = data[data["solver"] == "peo_greedy"]
# greedy = data[data["solver"] == "greedy"]
# dp = data[data["solver"] == "tree_dp"]
# dmds = data[data["solver"] == "dmds"]
# ilp = data[data["solver"] == "ilp"]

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
opt = base[(base["solver"] == "ilp") & (base["status"] == "set_solved")].groupby("instance")["size"].min().rename("optimum")
assert opt.index.nunique() == base["instance"].nunique(), "instance without ILP optimum"
data = base.merge(opt, on="instance")

# optimality info
data["ratio"] = data["size"] / data["optimum"]
data["extra"] = data["size"] - data["optimum"]

# get the parameters for each instance
man = (pd.read_csv(inst_csv)[["name", "param"]].rename(columns={"name": "instance"}))
data = data.merge(man, on="instance")

        ###########################

# effective runtime
# last improvement time per dmds run
rows = []
for f in glob.glob(str(ROOT / "results" / "tuning" / "traces" / "*.csv")):
    t = pd.read_csv(f)
    stem, seed = os.path.basename(f)[:-4].rsplit("_seed", 1)
    # take the last improvement that isn't marked as end
    last = t.loc[t["event"] != "end", "time_s"].max()
    # add it to a table with instance names and seed
    rows.append({"instance": stem + ".gr", "seed": int(seed), "last_improvement_s": last})

# convert to dataframe
traces = pd.DataFrame(rows)
# get the greedy reduced time for each instance
greedy_t = (data[data["solver"] == "greedy_reduced"].groupby("instance")["runtime_s"].median().rename("greedy_reduced_s"))
# add the two values to the dataframe
data = (data.merge(traces, on=["instance", "seed"], how="left").merge(greedy_t, on="instance", how="left"))

# mark the dmds entries
is_dmds = data["solver"] == "dmds"
# initialize the runtime by normal time
data["effective_time"] = data["runtime_s"]
# overwrite that time by effective for dmds entries
data.loc[is_dmds, "effective_time"] = data.loc[is_dmds, "last_improvement_s"] + data.loc[is_dmds, "greedy_reduced_s"]
assert data.loc[is_dmds, "effective_time"].notna().all(), "dmds run without trace"

        ###########################

ylabel = {"ratio": "size / optimum", "extra": "size − optimum", "effective_time": "effective runtime [s]", "peak_mem_mb": "peak memory [MB]"}
def create_fig(y_axis, solvers, x_axis):
    fig = plt.figure(figsize=(9, 11), layout="constrained")
    subfigs = fig.subfigures(2, 1)
    h = (data[data["solver"].isin(solvers) & (data["status"] == "set_solved")].groupby(["instance", "class", "param", "n", "omega", "solver"], as_index=False)[y_axis].median())
    for subfig, cls in zip(subfigs, ["chordal", "interval"]):
        # subplots setup
        share_x = False
        if x_axis == "n": share_x = True
        axes = subfig.subplots(2, 3, sharex=share_x, sharey=True).flatten()

        subfig.suptitle(cls)

        # filter by class
        part = h[h["class"] == cls]

        # create parameter list
        values = sorted(part["param"].unique())

        for ax, v in zip(axes, values):
            # filter by parameter value
            sub = part[part["param"] == v]

            for i, solver in enumerate(solvers):
                # filter by solver then create a table of x by y axis values
                med = sub[sub["solver"] == solver].groupby(x_axis)[y_axis].median()

                # add shift
                shift = 1
                if x_axis == "n":
                    shift = 1 + 0.05 * (int(i) - (len(solvers) - 1) / 2)

                # add all runs as transparent
                s = sub[sub["solver"] == solver]
                ax.scatter(s[x_axis] * shift, s[y_axis], s=10, color=COLORS[solver], alpha=0.45, linewidths=0)

                # add median as solid with lines
                ax.plot(med.index * shift, med.values, color=COLORS[solver], marker="o", ms=3, label=solver)

                # mark the point as hollow for partial solving
                every = data[(data["solver"] == solver) & (data["class"] == cls) & (data["param"] == v)]
                total = every.groupby(x_axis)["instance"].nunique()
                solved = s.groupby(x_axis)["instance"].nunique()
                partial = solved[solved < total[solved.index]].index
                ax.plot(partial * shift, med[partial], linestyle="none", marker="o", ms=3, color=COLORS[solver], markerfacecolor="white")


            # set up the axes
            if x_axis == "n":
                ax.set_xscale("log")
                subfig.supxlabel("number of vertices")

                ticks = [10, 50, 100, 500, 1000, 2500, 5000, 10000]
                ax.set_xticks(ticks, labels=[str(t) for t in ticks], rotation=45, ha="right", rotation_mode="anchor", fontsize=7)
                ax.minorticks_off()
            else:
                subfig.supxlabel("omega")
                ax.xaxis.set_major_locator(MaxNLocator(integer=True, nbins=5))

            if y_axis in ("runtime_s", "effective_time", "peak_mem_mb"): ax.set_yscale("log")

            if y_axis == "ratio" and cls == "chordal":
                axes[0].set_ylim(0.98, 2.1)
                axes[0].set_yticks([1.0, 1.25, 1.5, 1.75, 2.0])

            ax.set_title(f"{'k' if cls == 'chordal' else 'r'} = {v:g}", fontsize=9)

            subfig.supylabel(ylabel[y_axis])

        # unused panels
        for ax in axes[len(values):]:
            ax.axis("off")

    # add legend to the unused placement in interval half
    subfigs[1].axes[-1].legend(*subfigs[0].axes[0].get_legend_handles_labels(), loc="center")

    return fig

        ###########################

HEUR_Q = ["greedy", "greedy_reduced", "peo_greedy", "dmds"]
ALL = ["greedy", "greedy_reduced", "peo_greedy", "interval_sweep", "tree_dp", "ilp", "dmds"]
HEURISTIC = ["greedy", "greedy_reduced", "peo_greedy", "dmds"]
EXACT = ["interval_sweep", "tree_dp", "ilp"]
MEM = ["greedy", "tree_dp", "ilp"]

# heuristic quality in n
figure = create_fig("extra", HEURISTIC, "n")
figure.savefig(pdf_dir / "heuristics_quality_extra.pdf")
figure.savefig(img_dir / "heuristics_quality_extra.png", dpi=300)
plt.close(figure)

figure = create_fig("ratio", HEURISTIC, "n")
figure.savefig(pdf_dir / "heuristics_quality_ratio.pdf")
figure.savefig(img_dir / "heuristics_quality_ratio.png", dpi=300)
plt.close(figure)

# runtime in n
figure = create_fig("effective_time", ALL, "n")
figure.savefig(pdf_dir / "runtime_all.pdf")
figure.savefig(img_dir / "runtime_all.png", dpi=300)
plt.close(figure)

figure = create_fig("effective_time", EXACT, "n")
figure.savefig(pdf_dir / "runtime_exact.pdf")
figure.savefig(img_dir / "runtime_exact.png", dpi=300)
plt.close(figure)

figure = create_fig("effective_time", HEURISTIC, "n")
figure.savefig(pdf_dir / "runtime_heuristic.pdf")
figure.savefig(img_dir / "runtime_heuristic.png", dpi=300)
plt.close(figure)

# runtime in omega
figure = create_fig("effective_time", EXACT, "omega")
figure.savefig(pdf_dir / "runtime_exact_omega.pdf")
figure.savefig(img_dir / "runtime_exact_omega.png", dpi=300)
plt.close(figure)

# memory in n
figure = create_fig("peak_mem_mb", MEM, "n")
figure.savefig(pdf_dir / "memory.pdf")
figure.savefig(img_dir / "memory.png", dpi=300)
plt.close(figure)

figure = create_fig("peak_mem_mb", ALL, "n")
figure.savefig(pdf_dir / "memory_all.pdf")
figure.savefig(img_dir / "memory_all.png", dpi=300)
plt.close(figure)


