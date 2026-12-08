import os
import re
import numpy as np
import matplotlib.pyplot as plt

# Resolve project root directory automatically
BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INPUT_FILE = os.path.join(BASE_DIR, "results", "D1_results.out")
FIG_DIR = os.path.join(BASE_DIR, "figures")
os.makedirs(FIG_DIR, exist_ok=True)

DATASETS = [
    "data/ca-GrQc.txt",
    "data/email-Enron.txt",
    "data/com-amazon.ungraph.txt",
    "data/com-dblp.ungraph.txt",
    "data/roadNet-PA.txt",
]

LABELS = {
    "data/ca-GrQc.txt": "ca-GrQc",
    "data/email-Enron.txt": "email-Enron",
    "data/com-amazon.ungraph.txt": "com-amazon",
    "data/com-dblp.ungraph.txt": "com-dblp",
    "data/roadNet-PA.txt": "roadNet-PA",
}

def parse_results(path):
    """Parse raw benchmark logs and verify exact triangle counts across all runs."""
    with open(path, "r") as f:
        text = f.read()

    blocks = text.split("Dataset             :")[1:]
    omp_data = []
    tri_check = {}

    for b in blocks:
        ds = [l.strip() for l in b.strip().splitlines() if l.strip()][0]
        algo = re.search(r"Algorithm\s*:\s*(.+)", b).group(1).strip()
        tri = int(re.search(r"Triangles\s*:\s*(\d+)", b).group(1))
        med = float(re.search(r"(?:Seq|Omp) Median time\s*:\s*([\d.]+)", b).group(1))
        raw_match = re.search(r"Raw times\s*:\s*([0-9.\s]+)", b)
        raw = [float(x) for x in raw_match.group(1).split()] if raw_match else [med]

        # Verify consistent triangle count across all algorithms and thread counts
        if ds in tri_check:
            assert tri_check[ds] == tri, f"Triangle count mismatch on {ds}!"
        else:
            tri_check[ds] = tri

        m_omp = re.search(r"Threads / Sched\s*:\s*(\d+)\s*\|\s*([^|]+)\|\s*bind=(\S+)", b)
        if m_omp:
            omp_data.append({
                "dataset": ds,
                "algo": algo,
                "threads": int(m_omp.group(1)),
                "sched": m_omp.group(2).strip(),
                "bind": m_omp.group(3).strip(),
                "median": med,
                "raw": np.array(raw),
            })

    print("Triangle count verification passed across all runs:", tri_check)
    return omp_data

def get_entry(omp_data, ds, algo, threads, sched, bind="close"):
    """Retrieve entry dictionary for a specific configuration."""
    for r in omp_data:
        if (r["dataset"] == ds and r["algo"] == algo and
            r["threads"] == threads and r["sched"] == sched and r["bind"] == bind):
            return r
    return None

def get_med(omp_data, ds, algo, threads, sched, bind="close"):
    """Retrieve median execution time (in seconds) for a specific configuration."""
    return get_entry(omp_data, ds, algo, threads, sched, bind)["median"]

def get_iqr_ms(omp_data, ds, algo, threads, sched, bind="close"):
    """Retrieve median and IQR error bars (in ms) for a specific configuration."""
    r = get_entry(omp_data, ds, algo, threads, sched, bind)
    med = r["median"] * 1000.0
    q25, q75 = np.percentile(r["raw"] * 1000.0, [25, 75])
    return med, max(0.0, med - q25), max(0.0, q75 - med)

def main():
    omp_data = parse_results(INPUT_FILE)
    threads_list = [1, 2, 4, 8, 16, 32]
    x = np.arange(len(DATASETS))

    # Figure 1: Strong Scaling & Parallel Efficiency (Two-Pointer, dynamic,64, close)
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11, 4.3), dpi=300)
    ax1.plot(threads_list, threads_list, "k--", label="Ideal ($S_p = P$)")
    for ds in DATASETS:
        t1 = get_med(omp_data, ds, "Two-Pointer", 1, "dynamic,64", "close")
        sp, sp_low, sp_high = [], [], []
        for p in threads_list:
            r = get_entry(omp_data, ds, "Two-Pointer", p, "dynamic,64", "close")
            s_med = t1 / r["median"]
            q25, q75 = np.percentile(r["raw"], [25, 75])
            sp.append(s_med)
            sp_low.append(max(0.0, s_med - (t1 / q75)))
            sp_high.append(max(0.0, (t1 / q25) - s_med))
        ax1.errorbar(threads_list, sp, yerr=[sp_low, sp_high], marker="o", capsize=2.5, label=LABELS[ds])
        ax2.plot(threads_list, [(s / p) * 100.0 for s, p in zip(sp, threads_list)], marker="o", label=LABELS[ds])

    ax1.set_title("(a) Relative Speedup (dynamic,64)")
    ax1.set_xlabel("Number of Threads (P)")
    ax1.set_ylabel("Relative Speedup ($T_1 / T_P$)")
    ax1.set_xticks(threads_list)
    ax1.grid(True, linestyle=":", alpha=0.6)
    ax1.legend(fontsize=8)

    ax2.axhline(100, color="k", linestyle="--", linewidth=1)
    ax2.set_title("(b) Parallel Efficiency (dynamic,64)")
    ax2.set_xlabel("Number of Threads (P)")
    ax2.set_ylabel("Parallel Efficiency (%)")
    ax2.set_xticks(threads_list)
    ax2.grid(True, linestyle=":", alpha=0.6)
    plt.tight_layout()
    plt.savefig(os.path.join(FIG_DIR, "fig1_strong_scaling.png"))
    plt.close()

    # Figure 2: Scheduling Policies & Chunk Size Sensitivity at P=32
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11, 4.3), dpi=300)
    for idx, sched in enumerate(["static", "guided", "dynamic,64"]):
        vals = [
            get_med(omp_data, ds, "Two-Pointer", 1, sched, "close") /
            get_med(omp_data, ds, "Two-Pointer", 32, sched, "close")
            for ds in DATASETS
        ]
        ax1.bar(x + (idx - 1) * 0.25, vals, width=0.25, label=sched)

    ax1.set_title("(a) Relative Speedup at P=32 by Schedule")
    ax1.set_xticks(x)
    ax1.set_xticklabels([LABELS[d] for d in DATASETS], rotation=20, fontsize=8)
    ax1.set_ylabel("Relative Speedup ($T_1 / T_{32}$)")
    ax1.grid(True, axis="y", linestyle=":", alpha=0.6)
    ax1.legend(fontsize=8)

    chunks = ["dynamic,1", "dynamic,16", "dynamic,64", "dynamic,256", "guided,64"]
    for ds in ["data/email-Enron.txt", "data/com-dblp.ungraph.txt"]:
        stats = [get_iqr_ms(omp_data, ds, "Two-Pointer", 32, c, "close") for c in chunks]
        ax2.errorbar(chunks, [s[0] for s in stats], yerr=[[s[1] for s in stats], [s[2] for s in stats]],
                     marker="s", capsize=2.5, label=LABELS[ds])

    ax2.set_title("(b) Chunk Size Sensitivity at P=32")
    ax2.set_xlabel("OpenMP Schedule")
    ax2.set_ylabel("Median Counting Time (ms)")
    ax2.grid(True, linestyle=":", alpha=0.6)
    ax2.legend(fontsize=8)
    plt.tight_layout()
    plt.savefig(os.path.join(FIG_DIR, "fig2_scheduling_chunk.png"))
    plt.close()

    # Figure 3: Algorithmic Comparison (Two-Pointer vs. Binary-Search)
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11, 4.3), dpi=300)
    tp_stats = [get_iqr_ms(omp_data, ds, "Two-Pointer", 32, "dynamic,64", "close") for ds in DATASETS]
    bs_stats = [get_iqr_ms(omp_data, ds, "Binary-Search", 32, "dynamic,64", "close") for ds in DATASETS]
    ax1.bar(x - 0.18, [s[0] for s in tp_stats], yerr=[[s[1] for s in tp_stats], [s[2] for s in tp_stats]],
            width=0.36, capsize=2, label="Two-Pointer")
    ax1.bar(x + 0.18, [s[0] for s in bs_stats], yerr=[[s[1] for s in bs_stats], [s[2] for s in bs_stats]],
            width=0.36, capsize=2, label="Binary-Search")
    ax1.set_yscale("log")
    ax1.set_title("(a) Runtime at P=32 (Log Scale)")
    ax1.set_xticks(x)
    ax1.set_xticklabels([LABELS[d] for d in DATASETS], rotation=20, fontsize=8)
    ax1.set_ylabel("Median Counting Time (ms)")
    ax1.grid(True, axis="y", linestyle=":", alpha=0.6)
    ax1.legend(fontsize=8)

    for ds in ["data/com-dblp.ungraph.txt", "data/email-Enron.txt"]:
        s_tp = [get_iqr_ms(omp_data, ds, "Two-Pointer", p, "dynamic,64", "close") for p in threads_list]
        s_bs = [get_iqr_ms(omp_data, ds, "Binary-Search", p, "dynamic,64", "close") for p in threads_list]
        ax2.errorbar(threads_list, [s[0] for s in s_tp], yerr=[[s[1] for s in s_tp], [s[2] for s in s_tp]],
                     marker="o", capsize=2, label=f"{LABELS[ds]} (Two-Pointer)")
        ax2.errorbar(threads_list, [s[0] for s in s_bs], yerr=[[s[1] for s in s_bs], [s[2] for s in s_bs]],
                     marker="^", linestyle="--", capsize=2, label=f"{LABELS[ds]} (Binary-Search)")

    ax2.set_yscale("log")
    ax2.set_title("(b) Strong Scaling Comparison")
    ax2.set_xlabel("Number of Threads (P)")
    ax2.set_ylabel("Median Counting Time (ms)")
    ax2.set_xticks(threads_list)
    ax2.grid(True, linestyle=":", alpha=0.6)
    ax2.legend(fontsize=7)
    plt.tight_layout()
    plt.savefig(os.path.join(FIG_DIR, "fig3_tp_vs_bsearch.png"))
    plt.close()

    # Figure 4: Hardware Thread Affinity (close vs. spread)
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11, 4.3), dpi=300)
    for ax, ds, title in zip([ax1, ax2], ["data/com-dblp.ungraph.txt", "data/roadNet-PA.txt"], ["(a) com-dblp (dynamic,64)", "(b) roadNet-PA (dynamic,64)"]):
        for bind in ["close", "spread"]:
            st = [get_iqr_ms(omp_data, ds, "Two-Pointer", p, "dynamic,64", bind) for p in threads_list]
            ax.errorbar(threads_list, [s[0] for s in st], yerr=[[s[1] for s in st], [s[2] for s in st]],
                        marker="o", capsize=2.5, label=f"OMP_PROC_BIND={bind}")
        ax.set_yscale("log")
        ax.set_title(title)
        ax.set_xlabel("Number of Threads (P)")
        ax.set_ylabel("Median Counting Time (ms)")
        ax.set_xticks(threads_list)
        ax.grid(True, linestyle=":", alpha=0.6)
        ax.legend(fontsize=8)

    plt.tight_layout()
    plt.savefig(os.path.join(FIG_DIR, "fig4_affinity_numa.png"))
    plt.close()

    print("Success! All 4 figures generated in figures/:")

if __name__ == "__main__":
    main()
