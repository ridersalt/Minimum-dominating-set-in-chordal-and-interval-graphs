from pathlib import Path
import glob, os
import pandas as pd
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent.parent
res_csv = ROOT / "results" / "tuning2" / "dmds_tune" / "results.csv"
inst_csv = ROOT / "instances" / "tuning2" / "dmds_tune" / "manifest.csv"
base = pd.read_csv(res_csv)
fig_dir = ROOT / "figures"
fig_dir.mkdir(exist_ok=True)
img_dir = fig_dir / "img"
img_dir.mkdir(exist_ok=True)


exact = base[base["solver"].isin(["ilp", "interval_sweep"]) & (base["status"] == "set_solved")]

# optimum
opt = exact.groupby("instance")["size"].min().rename("optimum")
data = base.merge(opt, on="instance")

# exact solver time
exact_t = exact.groupby("instance")["runtime_s"].median().rename("exact_time")
data = data.merge(exact_t, on="instance")

# get the parameters for each instance
man = (pd.read_csv(inst_csv)[["name", "param"]].rename(columns={"name": "instance"}))
data = data.merge(man, on="instance")

# effective runtime
# last improvement time per dmds run
rows = []
for f in glob.glob(str(ROOT / "results" / "tuning2" / "dmds_tune" / "traces" / "*.csv")):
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

# keep the dmds entries
data = data[data["solver"] == "dmds"]
# compute effective for dmds entries
data["dmds_time"] = data["last_improvement_s"] + data["greedy_reduced_s"]
data["avg_deg"] = 2 * data["m"] / data["n"]
data["optimal"] = data["size"] == data["optimum"]
data.loc[~data["optimal"], "dmds_time"] = None

        ###########################

table = (data.groupby(["class", "n", "param"]).agg(avg_deg=("avg_deg", "mean"),
                                                   omega=("omega", "median"),
                                                   optimal=("optimal", "sum"),
                                                   exact_time=("exact_time", "median"),
                                                   runs=("optimal", "size"),
                                                   dmds_time=("dmds_time", "median")).reset_index())

table["optimal"] = table["optimal"].astype(str) + "/" + table["runs"].astype(str)
table = table.drop(columns=["runs"])

print(table.to_string(index=False))

table.to_csv(fig_dir / "dmds_tune_table.csv")

shown = table.copy()
shown["param"] = shown["param"].map("{:g}".format)
shown = shown.round(3).fillna("--")

fig, ax = plt.subplots(figsize=(11, 3))
ax.axis("off")
tbl = ax.table(cellText=shown.values, colLabels=shown.columns, loc="center", cellLoc="center")
tbl.scale(1, 1.6)                                    # taller rows
fig.savefig(img_dir / "dmds_tune_table.png", dpi=300, bbox_inches="tight")
plt.close(fig)