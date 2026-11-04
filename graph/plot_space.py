#!/usr/bin/env python3
"""
plot_space.py - Plots Objective 2 Space Utilization Comparison.
Reads graph/space_utilization.csv and generates graph/space_utilization.png.
"""

import os
import csv
import matplotlib.pyplot as plt

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    csv_path = os.path.join(script_dir, "space_utilization.csv")

    if not os.path.exists(csv_path):
        print(f"Error: {csv_path} not found.")
        return

    strategies = []
    slot_sizes = []
    pages = []
    total_sizes = []
    data_sizes = []
    overhead_sizes = []
    utilizations = []

    with open(csv_path, "r") as f:
        reader = csv.DictReader(f)
        for row in reader:
            strategies.append(row["Strategy"])
            slot_sizes.append(row["SlotSize"])
            pages.append(int(row["Pages"]))
            total_sizes.append(float(row["TotalSizeKB"]))
            data_sizes.append(float(row["ActualDataKB"]))
            overhead_sizes.append(float(row["OverheadKB"]))
            utilizations.append(float(row["UtilizationPct"]))

    labels = [
        "Slotted\n(Variable)" if s == "Slotted-Page" else f"Static\n({sz}B)"
        for s, sz in zip(strategies, slot_sizes)
    ]

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(14, 5.5))
    fig.suptitle("ToyDB Objective 2: Slotted-Page vs. Static Record Space Utilization", fontsize=14, fontweight='bold')

    colors = ['#2ca02c'] + ['#1f77b4', '#aec7e8', '#ffbb78', '#ff7f0e', '#d62728', '#8c564b']

    # -------------------------------------------------------------------------
    # Plot 1: Space Utilization Percentage
    # -------------------------------------------------------------------------
    bars1 = ax1.bar(labels, utilizations, color=colors, edgecolor='black', linewidth=0.8)
    ax1.set_title("1. Effective Space Utilization (%)", fontsize=12, fontweight='bold')
    ax1.set_ylabel("Space Utilization (%)", fontsize=10)
    ax1.set_ylim(0, 105)
    ax1.grid(axis='y', linestyle=':', alpha=0.7)

    for bar in bars1:
        yval = bar.get_height()
        ax1.text(bar.get_x() + bar.get_width()/2.0, yval + 1.5, f"{yval:.1f}%",
                 ha='center', va='bottom', fontsize=9, fontweight='bold')

    # -------------------------------------------------------------------------
    # Plot 2: Disk Size Breakdown (Actual Data vs Overhead/Fragmentation)
    # -------------------------------------------------------------------------
    x = range(len(labels))
    ax2.bar(x, data_sizes, label='Actual Record Data', color='#2ca02c', edgecolor='black', linewidth=0.8)
    ax2.bar(x, overhead_sizes, bottom=data_sizes, label='Internal Fragmentation & Overhead', color='#d62728', alpha=0.8, edgecolor='black', linewidth=0.8)

    ax2.set_title("2. Disk Allocation Breakdown (KB)", fontsize=12, fontweight='bold')
    ax2.set_ylabel("Total Disk Space (KB)", fontsize=10)
    ax2.set_xticks(list(x))
    ax2.set_xticklabels(labels)
    ax2.grid(axis='y', linestyle=':', alpha=0.7)
    ax2.legend(loc='upper left')

    for i, total in enumerate(total_sizes):
        ax2.text(i, total + 120, f"{int(total)} KB\n({pages[i]} pgs)",
                 ha='center', va='bottom', fontsize=8, fontweight='bold')

    plt.tight_layout()
    output_png = os.path.join(script_dir, "space_utilization.png")
    plt.savefig(output_png, dpi=300)
    print(f"[✔] Space utilization graph saved to {output_png}")

if __name__ == "__main__":
    main()
