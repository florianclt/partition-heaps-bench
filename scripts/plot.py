"""Plot a results CSV produced by `pqbench sweep`.

Usage: python3 scripts/plot.py results/results.csv  ->  writes fig_*.png next to the CSV.
"""
import re
import sys
from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd

csv = Path(sys.argv[1] if len(sys.argv) > 1 else "results.csv")
df = pd.read_csv(csv)
outdir = csv.parent
COLORS = {"binary": "#3a6787", "4-ary": "#2c7a4c", "pairing": "#a8710f", "lp": "#cf4f1c"}


def param(p, name):
    m = re.search(rf"{name}=([\d.]+)", p)
    return float(m.group(1)) if m else None


def lines(sub, x, y, xlabel, ylabel, title, fname, logx=True, logy=False):
    fig, ax = plt.subplots(figsize=(6.4, 4))
    for heap, g in sub.groupby("heap"):
        g = g.sort_values(x)
        ax.plot(g[x], g[y], marker="o", label=heap, color=COLORS.get(heap))
    ax.set(xlabel=xlabel, ylabel=ylabel, title=title)
    if logx: ax.set_xscale("log")
    if logy: ax.set_yscale("log")
    ax.grid(alpha=.3); ax.legend()
    fig.tight_layout(); fig.savefig(outdir / fname, dpi=160); plt.close(fig)
    print("wrote", outdir / fname)


dj = df[df.workload == "dijkstra"].copy()
rnd = dj[dj.params.str.startswith("random")].copy()
rnd["deg"] = rnd.params.map(lambda p: param(p, "deg"))
rnd["nn"] = rnd.params.map(lambda p: param(p, "n"))

# 1) density sweep (largest n group with several degrees)
n_dens = rnd.groupby("nn").deg.nunique().idxmax() if len(rnd) else None
if n_dens:
    d = rnd[rnd.nn == n_dens]
    lines(d, "deg", "ratio_to_best", "average degree m/n", "time / best heap",
          f"Dijkstra, random graphs, n={int(n_dens)}", "fig_density.png")

# 2) size sweep at deg=16
s = rnd[rnd.deg == 16].copy()
if s.nn.nunique() > 1:
    s["ns_per_edge"] = s.median_ms * 1e6 / s.m
    lines(s, "nn", "ns_per_edge", "n (vertices)", "ns per edge",
          "Dijkstra, random deg=16: size sweep", "fig_size.png")

# 3) decrease-key frequency sweep
tr = df[df.workload == "trace"].copy()
if len(tr):
    tr["k"] = tr.params.map(lambda p: param(p, "k"))
    for mode in ("middle", "min"):
        t = tr[tr.params.str.contains(f"mode={mode}")]
        if len(t):
            lines(t, "k", "ratio_to_best", "decrease-keys per round (k)", "time / best heap",
                  f"Synthetic trace, decrease mode={mode}", f"fig_decrease_{mode}.png", logx=False)

# 4) tail latency of delete-min: amortized vs worst case
if len(dj):
    agg = dj.groupby("heap")[["pop_p50", "pop_p99", "pop_max"]].median()
    ax = agg.plot.bar(logy=True, figsize=(6.4, 4), color=["#8fb3cf", "#3a6787", "#15202a"])
    ax.set(ylabel=f"delete-min latency ({df.tick_unit.iloc[0]})", xlabel="",
           title="Delete-min latency across Dijkstra runs (median over runs)")
    ax.grid(alpha=.3, axis="y")
    plt.tight_layout(); plt.savefig(outdir / "fig_latency.png", dpi=160); plt.close()
    print("wrote", outdir / "fig_latency.png")