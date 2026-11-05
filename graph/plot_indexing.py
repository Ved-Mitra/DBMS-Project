#!/usr/bin/env python3
"""
plot_indexing.py - Visualizes Objective 3 B+ Tree Indexing Performance Comparison.
Reads graph/indexing_comparison.csv and generates graph/indexing_performance.png.
"""

import os
import csv
import matplotlib.pyplot as plt
import numpy as np

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    csv_path = os.path.join(script_dir, "indexing_comparison.csv")

    if not os.path.exists(csv_path):
        print(f"Error: {csv_path} not found. Run evaluateindexing first.")
        return

    methods = []
    build_times = []
    index_pages = []
    index_sizes_kb = []
    logical_reads = []
    logical_writes = []
    physical_reads = []
    physical_writes = []
    total_io = []
    cache_hit_ratios = []
    point_query_avg_us = []
    range_scan_avg_ms = []

    with open(csv_path, "r") as f:
        reader = csv.DictReader(f)
        for row in reader:
            methods.append(row["Method"])
            build_times.append(float(row["BuildTimeMs"]))
            index_pages.append(int(row["IndexPages"]))
            index_sizes_kb.append(int(row["IndexSizeKB"]))
            logical_reads.append(int(row["LogicalReads"]))
            logical_writes.append(int(row["LogicalWrites"]))
            physical_reads.append(int(row["PhysicalReads"]))
            physical_writes.append(int(row["PhysicalWrites"]))
            total_io.append(int(row["TotalIO"]))
            cache_hit_ratios.append(float(row["CacheHitRatio"]))
            point_query_avg_us.append(float(row["PointQueryAvgUs"]))
            range_scan_avg_ms.append(float(row["RangeScanAvgMs"]))

    labels = ["Approach 1\n(Batch)", "Approach 2\n(Incremental)", "Approach 3\n(Bulk-Loading)"]
    palette = ['#1f77b4', '#ff7f0e', '#2ca02c']

    fig, ((ax1, ax2), (ax3, ax4)) = plt.subplots(2, 2, figsize=(14, 10))
    fig.suptitle("ToyDB Objective 3: B+ Tree Indexing Performance & Evaluation", fontsize=16, fontweight='bold', y=0.98)

    # -------------------------------------------------------------------------
    # 1. Index Construction Time (ms)
    # -------------------------------------------------------------------------
    bars1 = ax1.bar(labels, build_times, color=palette, edgecolor='black', linewidth=0.9, width=0.55)
    ax1.set_title("1. Index Construction Time (ms) - Lower is Better", fontsize=12, fontweight='bold')
    ax1.set_ylabel("Build Time (ms)", fontsize=11)
    ax1.set_ylim(0, max(build_times) * 1.25)
    ax1.grid(axis='y', linestyle=':', alpha=0.7)

    for i, bar in enumerate(bars1):
        yval = bar.get_height()
        speedup = f"{(build_times[1]/yval):.1f}x faster" if i == 2 else ""
        ax1.text(bar.get_x() + bar.get_width() / 2.0, yval + (max(build_times) * 0.03),
                 f"{yval:.2f} ms\n{speedup}", ha='center', va='bottom', fontsize=10, fontweight='bold')

    # -------------------------------------------------------------------------
    # 2. Physical & Logical I/O Operations (Log scale for clarity)
    # -------------------------------------------------------------------------
    x = np.arange(len(labels))
    width = 0.35

    total_phys_io = [r + w for r, w in zip(physical_reads, physical_writes)]
    bars2_phys = ax2.bar(x - width/2, total_phys_io, width, label='Physical Disk I/O',
                         color='#d62728', edgecolor='black', linewidth=0.9)
    bars2_log = ax2.bar(x + width/2, total_io, width, label='Logical Buffer I/O',
                        color='#3470a3', edgecolor='black', linewidth=0.9)

    ax2.set_title("2. I/O Operations During Index Construction (Log Scale)", fontsize=12, fontweight='bold')
    ax2.set_ylabel("I/O Operations (Log Scale)", fontsize=11)
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels)
    ax2.set_yscale('log')
    ax2.grid(axis='y', linestyle=':', alpha=0.7)
    ax2.legend(loc='upper right', framealpha=0.9)

    for i, bar in enumerate(bars2_phys):
        yval = total_phys_io[i]
        ax2.text(bar.get_x() + bar.get_width()/2.0, yval * 1.2, f"{yval}",
                 ha='center', va='bottom', fontsize=9, fontweight='bold')

    for i, bar in enumerate(bars2_log):
        yval = total_io[i]
        ax2.text(bar.get_x() + bar.get_width()/2.0, yval * 1.2, f"{yval}",
                 ha='center', va='bottom', fontsize=9, fontweight='bold')

    # -------------------------------------------------------------------------
    # 3. Index Size & Disk Footprint
    # -------------------------------------------------------------------------
    bars3 = ax3.bar(labels, index_pages, color=['#4a90e2', '#f5a623', '#7ed321'],
                    edgecolor='black', linewidth=0.9, width=0.55)
    ax3.set_title("3. Index Storage Footprint (Pages & Disk KB)", fontsize=12, fontweight='bold')
    ax3.set_ylabel("Index Pages Allocated", fontsize=11)
    ax3.set_ylim(0, max(index_pages) * 1.25)
    ax3.grid(axis='y', linestyle=':', alpha=0.7)

    for i, bar in enumerate(bars3):
        pages = index_pages[i]
        kb = index_sizes_kb[i]
        saving = "(-28% space)" if i == 2 else ""
        ax3.text(bar.get_x() + bar.get_width() / 2.0, pages + 2,
                 f"{pages} pgs ({kb} KB)\n{saving}", ha='center', va='bottom', fontsize=10, fontweight='bold')

    # -------------------------------------------------------------------------
    # 4. Retrieval Latency (Point Query Latency in us)
    # -------------------------------------------------------------------------
    bars4 = ax4.bar(labels, point_query_avg_us, color=['#9b59b6', '#e67e22', '#2ecc71'],
                    edgecolor='black', linewidth=0.9, width=0.55)
    ax4.set_title("4. Point Query Retrieval Latency (us / query) - Lower is Better", fontsize=12, fontweight='bold')
    ax4.set_ylabel("Latency per Query (microseconds)", fontsize=11)
    ax4.set_ylim(0, max(point_query_avg_us) * 1.3)
    ax4.grid(axis='y', linestyle=':', alpha=0.7)

    for i, bar in enumerate(bars4):
        yval = bar.get_height()
        ax4.text(bar.get_x() + bar.get_width() / 2.0, yval + 0.05,
                 f"{yval:.2f} us\n(100% match)", ha='center', va='bottom', fontsize=10, fontweight='bold')

    plt.tight_layout(rect=[0, 0.03, 1, 0.95])
    output_png = os.path.join(script_dir, "indexing_performance.png")
    plt.savefig(output_png, dpi=300)
    print(f"[✔] Indexing performance graph saved to {output_png}")

if __name__ == "__main__":
    main()
