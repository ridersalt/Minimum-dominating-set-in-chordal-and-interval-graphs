from pathlib import Path
import glob, os
import pandas as pd
import matplotlib.pyplot as plt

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


# get the ilp time for each instance
ilp_t = (data[data["solver"] == "ilp"].groupby("instance")["runtime_s"].median().rename("ilp_time"))
data = data.merge(ilp_t, on="instance")

# keep the dmds entries
data = data[data["solver"] == "dmds"]
# compute effective for dmds entries
data["dmds_time"] = data["last_improvement_s"] + data["greedy_reduced_s"]
assert data["dmds_time"].notna().all(), "dmds run without trace"

        ###########################

COLORS = {"chordal": "#0072B2", "interval": "#E69F00"}
fig, ax = plt.subplots(figsize=(6, 5.5), layout="constrained")

for cls, color in COLORS.items():
    c = data[data["class"] == cls]

    ok = c[c["size"] == c["optimum"]]
    ax.scatter(ok["ilp_time"], ok["dmds_time"], s=12, color=color, alpha=0.5, linewidths=0, label=cls)

    # never reached: × at the top edge
    miss = c[c["size"] > c["optimum"]]
    if len(miss) > 0:
        ax.scatter(miss["ilp_time"], [1.0] * len(miss), marker="x", color=color, transform=ax.get_xaxis_transform(), clip_on=False, label=f"{cls}: optimum not reached")

ax.set_xscale("log")
ax.set_yscale("log")
ax.set_xlim(1e-6, 100)
ax.set_ylim(0.5e-6, 100)

# diagonal line
ax.plot([1e-6, 100], [1e-6, 100], color="gray", linestyle="--", linewidth=1)
ax.text(2e-1, 1e-5, "DmDS faster", color="gray")
ax.text(2e-6, 1e0, "ILP faster", color="gray")

ax.set_xlabel("ILP runtime [s]")
ax.set_ylabel("DmDS time (greedy + last improvement)")
ax.legend(loc="upper left", fontsize=8)

fig.savefig(pdf_dir / "dmds_vs_ilp.pdf")
fig.savefig(img_dir / "dmds_vs_ilp.png", dpi=300)
plt.close(fig)