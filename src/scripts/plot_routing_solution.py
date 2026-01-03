from pathlib import Path
import re
import argparse

import numpy as np
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.colors import Normalize
import matplotlib.patches as mpatches


def parse_args():
    ap = argparse.ArgumentParser(
        description="Plot global routing congestion (segments) with overflow in red."
    )
    ap.add_argument("input", help="Global routing input file (e.g., public1_32.txt)")
    ap.add_argument("output", help="Global routing result file (e.g., public1_32.out)")
    ap.add_argument("--out-img", default="routing_congestion_segments.png",
                    help="Output PNG filename (default: routing_congestion_segments.png)")
    ap.add_argument("--dpi", type=int, default=200, help="Figure DPI (default: 200)")
    ap.add_argument("--fig-w", type=float, default=10.0, help="Figure width (default: 10)")
    ap.add_argument("--lw", type=float, default=10.0, help="Line width (default: 1.0)")
    ap.add_argument("--cmap", default="cividis",
                    help="Matplotlib colormap name (default: viridis)")
    # cmap = plt.get_cmap("viridis")    # 低=紫藍，高=黃綠
    # cmap = plt.get_cmap("cividis")    # 常見、對色盲也友善，低=藍，高=黃
    # cmap = plt.get_cmap("YlGnBu_r")
    
    ap.add_argument("--cap-order", choices=["HV", "VH"], default="HV",
                    help="Capacity order in input file. HV means Capacity H V. (default: HV)")
    return ap.parse_args()


def main():
    args = parse_args()

    # -----------------------------
    # File paths
    # -----------------------------
    inp_path = Path(args.input)
    out_path = Path(args.output)
    out_img = Path(args.out_img)

    assert inp_path.exists(), f"Missing input file: {inp_path}"
    assert out_path.exists(), f"Missing output file: {out_path}"

    # -----------------------------
    # Parse input: grid + capacities
    # -----------------------------
    grid_w = grid_h = None
    cap_a = cap_b = None  # ambiguous order in some benchmarks

    with inp_path.open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line.lower().startswith("grid"):
                _, w, h = line.split()
                grid_w, grid_h = int(w), int(h)
            elif line.lower().startswith("capacity"):
                _, a, b = line.split()
                cap_a, cap_b = int(a), int(b)
            if grid_w is not None and cap_a is not None:
                break

    assert grid_w is not None and grid_h is not None, "Failed to parse Grid from input."
    assert cap_a is not None and cap_b is not None, "Failed to parse Capacity from input."

    # Capacity order handling
    if args.cap_order == "HV":
        cap_h, cap_v = cap_a, cap_b
    else:  # "VH"
        cap_v, cap_h = cap_a, cap_b

    # Edge demand arrays
    demand_h = np.zeros((grid_w - 1, grid_h), dtype=np.int32)
    demand_v = np.zeros((grid_w, grid_h - 1), dtype=np.int32)

    # -----------------------------
    # Parse output: segments -> unit edges
    # -----------------------------
    seg_re = re.compile(r"^Segment\s+(-?\d+)\s+(-?\d+)\s+(-?\d+)\s+(-?\d+)\s*$")

    def add_unit_edges(x1, y1, x2, y2):
        if x1 == x2 and y1 == y2:
            return
        if x1 != x2 and y1 != y2:
            return

        if y1 == y2:
            y = y1
            step = 1 if x2 > x1 else -1
            for x in range(x1, x2, step):
                x_min = min(x, x + step)
                if 0 <= x_min < grid_w - 1 and 0 <= y < grid_h:
                    demand_h[x_min, y] += 1
        else:
            x = x1
            step = 1 if y2 > y1 else -1
            for y in range(y1, y2, step):
                y_min = min(y, y + step)
                if 0 <= x < grid_w and 0 <= y_min < grid_h - 1:
                    demand_v[x, y_min] += 1

    with out_path.open("r", encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.strip()
            m = seg_re.match(line)
            if m:
                x1, y1, x2, y2 = map(int, m.groups())
                add_unit_edges(x1, y1, x2, y2)

    # -----------------------------
    # Build line segments for plotting
    # -----------------------------
    segments = []
    values = []
    is_overflow = []

    # Horizontal edges
    for x in range(grid_w - 1):
        for y in range(grid_h):
            d = int(demand_h[x, y])
            if d <= 0:
                continue
            overflow = d > cap_h
            segments.append([(x, y), (x + 1, y)])
            values.append(d)
            is_overflow.append(overflow)

    # Vertical edges
    for x in range(grid_w):
        for y in range(grid_h - 1):
            d = int(demand_v[x, y])
            if d <= 0:
                continue
            overflow = d > cap_v
            segments.append([(x, y), (x, y + 1)])
            values.append(d)
            is_overflow.append(overflow)

    values = np.array(values, dtype=float)
    is_overflow = np.array(is_overflow, dtype=bool)

    max_demand = int(values.max()) if len(values) else 0
    num_overflow = int(is_overflow.sum()) if len(values) else 0

    # -----------------------------
    # Plot
    # -----------------------------
    fig_w = args.fig_w
    fig_h = fig_w * (grid_h / grid_w)
    fig, ax = plt.subplots(figsize=(fig_w, fig_h), dpi=args.dpi)

    # Background grid
    for x in range(grid_w):
        ax.plot([x, x], [0, grid_h - 1], linewidth=0.4, alpha=0.25)
    for y in range(grid_h):
        ax.plot([0, grid_w - 1], [y, y], linewidth=0.4, alpha=0.25)

    cmap = plt.get_cmap(args.cmap)
    norm = Normalize(vmin=1, vmax=max(1, max_demand))

    colors = []
    for d, ov in zip(values, is_overflow):
        if ov:
            colors.append((1.0, 0.0, 0.0, 0.95))
        else:
            r, g, b, a = cmap(norm(d))
            colors.append((r, g, b, 0.95))

    lws = args.lw  # uniform width (or you can change to demand-based)

    lc = LineCollection(segments, colors=colors, linewidths=lws,
                        capstyle="round", joinstyle="round")
    ax.add_collection(lc)

    ax.set_aspect("equal", adjustable="box")
    ax.set_xlim(-0.5, grid_w - 0.5)
    ax.set_ylim(-0.5, grid_h - 0.5)
    ax.set_xlabel("x (GCell index)")
    ax.set_ylabel("y (GCell index)")
    ax.set_title(
        f"Global Routing Congestion (Grid {grid_w}×{grid_h}) | "
        f"Capacity(H,V)=({cap_h},{cap_v}) | Overflow edges={num_overflow}"
    )

    sm = plt.cm.ScalarMappable(cmap=cmap, norm=norm)
    sm.set_array([])
    cbar = fig.colorbar(sm, ax=ax, fraction=0.035, pad=0.02)
    cbar.set_label("Edge demand (#nets passing)")

    overflow_patch = mpatches.Patch(color="red", label="Overflow (demand > capacity)")
    ax.legend(handles=[overflow_patch], loc="upper right", framealpha=0.9)

    fig.tight_layout()
    fig.savefig(out_img, bbox_inches="tight")
    plt.close(fig)

    print("Saved:", out_img)


if __name__ == "__main__":
    main()
