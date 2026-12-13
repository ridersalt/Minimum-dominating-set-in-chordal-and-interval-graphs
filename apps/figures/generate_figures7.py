from pathlib import Path
import glob
import pandas as pd
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parent.parent.parent
main = str(ROOT / "results" / "tuning" / "traces" / "*.csv")
tune = str(ROOT / "results" / "tuning2" / "dmds_tune" / "traces" / "*.csv")
fig_dir = ROOT / "figures"
fig_dir.mkdir(exist_ok=True)
img_dir = fig_dir / "img"
img_dir.mkdir(exist_ok=True)
pdf_dir = fig_dir / "pdf"
pdf_dir.mkdir(exist_ok=True)

cutoffs = [1, 2, 3, 5, 10]

for csv in [main, tune]:
    if csv == main:
        label = "main"
    else:
        label = "dmds_tune"

    rows = []
    for f in glob.glob(csv):
        t = pd.read_csv(f)
        end_time = t.loc[t["event"] == "end", "time_s"].iloc[0]
        final_size = t["size"].min()
        events = t[t["event"] != "end"].reset_index(drop=True)

        times = events["time_s"].tolist()
        sizes = events["size"].tolist()
        next_times = times[1:] + [end_time]

        for p in cutoffs:
            stop_time, stop_size = end_time, final_size
            for t_i, s_i, t_next in zip(times, sizes, next_times):
                if t_next - t_i > p:
                    stop_time = min(t_i + p, end_time)
                    stop_size = s_i
                    break
            rows.append({"run": Path(f).stem, "cutoff": p, "stop_time": stop_time, "stop_size": stop_size, "final_size": final_size, "end_time": end_time})

    cut = pd.DataFrame(rows)
    runs = cut["run"].nunique()
    cut["affected"] = cut["stop_size"] > cut["final_size"]

    summary = cut.groupby("cutoff").agg(
        affected=("affected", "sum"),
        median_stop=("stop_time", "median"),
        time_used=("stop_time", "sum"),
        time_full=("end_time", "sum"),
    )

    fig, ax = plt.subplots(figsize=(6, 3.5), layout="constrained")
    bars = ax.bar(summary.index.astype(str), summary["affected"], color="#882255")
    ax.bar_label(bars, fontsize=8)
    ax.set_xlabel("cutoff: seconds without improvement")
    ax.set_ylabel(f"runs affected (of {runs})")


    fig.savefig(pdf_dir / f"dmds_cutoff_{label}.pdf")
    fig.savefig(img_dir / f"dmds_cutoff_{label}.png", dpi=300)
    plt.close(fig)


    summary["affected"] = summary["affected"].astype(str) + "/" + str(runs)
    summary["time_saved"] = 1 - summary["time_used"] / summary["time_full"]
    print(summary)

    summary.to_csv(fig_dir / f"dmds_cutoff_{label}.csv")