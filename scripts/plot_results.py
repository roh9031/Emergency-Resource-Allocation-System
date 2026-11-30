"""Figures for the README and the report, from the experiment outputs.

Usage (from the repository root, needs `pip install pandas matplotlib`):
    ./build-release/reliefroute-experiments experiments/results/grid.csv 30
    python scripts/plot_results.py

Inputs (experiments/results/ is git-ignored; the Milton CSV is committed):
  experiments/results/grid.csv              synthetic grid, one row per run
  data/case_study/milton/sensitivity_results.csv
  experiments/results/runtime_grid.json     optional: GET /api/experiments/grid
                                            ?sizes=50,100,200,500&scarcity=0.5
                                            &reach=0.3&critical=0.3&seeds=10
Writes docs/figures/gap_heatmap.png, milton_sensitivity.png, runtime.png.

"gap" is the gap to the best method in the same run, (best - weighted) / best;
A4 is the exact optimum, so with A4 in every run it is the optimality gap.
Only plotting here: every number comes from the C++ programs.
"""
import argparse
import json
import os

import matplotlib

matplotlib.use("Agg")  # files only, no window
import matplotlib.pyplot as plt  # noqa: E402
import pandas as pd  # noqa: E402

# Fixed categorical order (one hue per method, never by rank)
METHOD_COLOR = {"A1": "#257de0", "A2": "#f47230", "A3": "#00b894", "A4": "#f2a600",
                "A5": "#ee7fac"}
METHOD_NAME = {"A1": "A1 greedy", "A2": "A2 max flow", "A3": "A3 max flow, then urgency",
               "A4": "A4 min-cost (optimum)", "A5": "A5 max-min fair"}
TEXT, TEXT_2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"
BLUES = ["#cce3fd", "#9dc8f7", "#6aabf1", "#338ced", "#2370cd", "#1757ac", "#0e3d7e"]


def style(ax):
    """Recessive grid and axes, text in text inks."""
    ax.set_facecolor("white")
    ax.grid(axis="y", color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    for side in ("left", "bottom"):
        ax.spines[side].set_color(AXIS)
    ax.tick_params(colors=TEXT_2, labelsize=9)
    ax.title.set_color(TEXT)
    ax.xaxis.label.set_color(TEXT_2)
    ax.yaxis.label.set_color(TEXT_2)


def gap_heatmap(grid_csv, out, method="A1", size=200):
    df = pd.read_csv(grid_csv)
    df = df[(df["method"] == method) & (df["sites"] == size)]
    seeds = df["seed"].nunique()
    table = df.pivot_table(index="scarcity", columns="reach", values="gap", aggfunc="mean")
    from matplotlib.colors import LinearSegmentedColormap
    cmap = LinearSegmentedColormap.from_list("blues", ["#ffffff"] + BLUES)
    fig, ax = plt.subplots(figsize=(6.2, 4.4), dpi=150)
    vmax = max(0.05, float(table.values.max()))
    im = ax.imshow(table.values, cmap=cmap, vmin=0, vmax=vmax, aspect="auto")
    ax.set_xticks(range(len(table.columns)), [f"{r:g}" for r in table.columns])
    ax.set_yticks(range(len(table.index)), [f"{s:g}" for s in table.index])
    ax.set_xlabel("reach (share of depots linked to each site)")
    ax.set_ylabel("scarcity  ρ = supply / demand")
    for i, row in enumerate(table.values):
        for j, v in enumerate(row):
            ax.text(j, i, f"{100 * v:.1f}%", ha="center", va="center", fontsize=9,
                    color="white" if v > 0.6 * vmax else TEXT)
    ax.set_title(f"{METHOD_NAME[method]}: mean gap vs best method in the run\n"
                 f"{size} sites, mean over critical shares and {seeds} seeds",
                 fontsize=10, color=TEXT, loc="left")
    for s in ax.spines.values():
        s.set_visible(False)
    ax.tick_params(colors=TEXT_2, labelsize=9, length=0)
    ax.xaxis.label.set_color(TEXT_2)
    ax.yaxis.label.set_color(TEXT_2)
    bar = fig.colorbar(im, ax=ax, fraction=0.046, pad=0.04,
                       format=matplotlib.ticker.PercentFormatter(1.0, decimals=0))
    bar.outline.set_visible(False)
    bar.ax.tick_params(colors=TEXT_2, labelsize=8)
    fig.tight_layout()
    fig.savefig(out)
    plt.close(fig)


def milton(sens_csv, out, methods=("A1", "A2", "A4", "A5")):
    df = pd.read_csv(sens_csv)
    order = list(dict.fromkeys(df["scenario"]))  # file order: rho, then deadline
    labels = [s.replace("rho", "ρ ").replace("_dl", "\n") + " min" for s in order]
    fig, axes = plt.subplots(2, 1, figsize=(9, 6.4), dpi=150, sharex=True)
    width = 0.8 / len(methods)
    for k, (col, title) in enumerate([("weighted", "Urgency-weighted kits delivered"),
                                      ("sites_with_nothing", "Counties that get nothing")]):
        ax = axes[k]
        for i, m in enumerate(methods):
            sub = df[df["method"] == m].set_index("scenario").reindex(order)
            xs = [x + (i - (len(methods) - 1) / 2) * width for x in range(len(order))]
            ax.bar(xs, sub[col], width=width * 0.9, color=METHOD_COLOR[m],
                   label=METHOD_NAME[m], edgecolor="white", linewidth=0.5)
        style(ax)
        ax.set_title(title, fontsize=10, loc="left")
        if col == "weighted":
            ax.yaxis.set_major_formatter(matplotlib.ticker.FuncFormatter(
                lambda v, _: f"{v / 1000:.0f}k"))
    axes[0].legend(frameon=False, fontsize=8, ncol=4, loc="upper left",
                   bbox_to_anchor=(0, -0.02), labelcolor=TEXT_2)
    axes[1].set_xticks(range(len(order)), labels)
    fig.suptitle("Hurricane Milton (51 counties, 45 hospitals): scarcity ρ × deadline",
                 x=0.01, ha="left", fontsize=11, color=TEXT)
    fig.tight_layout()
    fig.savefig(out)
    plt.close(fig)


def runtime(grid_json, grid_csv, out):
    fig, ax = plt.subplots(figsize=(6.4, 4.2), dpi=150)
    if grid_json and os.path.exists(grid_json):
        cells = pd.DataFrame(json.load(open(grid_json, encoding="utf-8"))["cells"])
        data = cells.groupby(["method", "size"])["meanRuntimeMs"].mean().reset_index()
        data = data.rename(columns={"meanRuntimeMs": "ms"})
        note = "scarcity 0.5, reach 0.3, 10 seeds"
    else:
        df = pd.read_csv(grid_csv)
        data = df.groupby(["method", "sites"])["runtime_ms"].mean().reset_index()
        data = data.rename(columns={"sites": "size", "runtime_ms": "ms"})
        note = "mean over the synthetic grid"
    for m in METHOD_COLOR:
        sub = data[data["method"] == m].sort_values("size")
        if sub.empty:
            continue
        ax.plot(sub["size"], sub["ms"], color=METHOD_COLOR[m], linewidth=2, marker="o",
                markersize=5, label=METHOD_NAME[m])
    ax.set_xscale("log")
    ax.set_yscale("log")
    sizes = sorted(data["size"].unique())
    ax.set_xticks(sizes, [str(int(s)) for s in sizes])
    ax.xaxis.set_minor_locator(matplotlib.ticker.NullLocator())
    ax.yaxis.set_major_formatter(matplotlib.ticker.FuncFormatter(lambda v, _: f"{v:g}"))
    style(ax)
    ax.set_xlabel("sites (depots = sites / 10)")
    ax.set_ylabel("runtime per instance (ms, log scale)")
    ax.set_title(f"Runtime vs instance size (Release build; {note})", fontsize=10, loc="left")
    ax.legend(frameon=False, fontsize=8, labelcolor=TEXT_2)
    fig.tight_layout()
    fig.savefig(out)
    plt.close(fig)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--grid", default="experiments/results/grid.csv")
    ap.add_argument("--sensitivity", default="data/case_study/milton/sensitivity_results.csv")
    ap.add_argument("--runtime-json", default="experiments/results/runtime_grid.json")
    ap.add_argument("--out", default="docs/figures")
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)
    gap_heatmap(args.grid, os.path.join(args.out, "gap_heatmap.png"))
    milton(args.sensitivity, os.path.join(args.out, "milton_sensitivity.png"))
    runtime(args.runtime_json, args.grid, os.path.join(args.out, "runtime.png"))
    print(f"wrote 3 figures to {args.out}/")


if __name__ == "__main__":
    main()
