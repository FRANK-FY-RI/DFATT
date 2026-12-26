#!/usr/bin/env python3
"""
Programmatic vector PDF figure generator for the DFATT technical research paper.
Reads actual benchmark outputs and generates paper/figures/fig1..fig5.pdf.
"""
from __future__ import annotations

import csv
import json
from pathlib import Path

import matplotlib as mpl
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.patches import Circle, FancyArrowPatch, FancyBboxPatch, Rectangle

mpl.rcParams["pdf.fonttype"] = 42
mpl.rcParams["ps.fonttype"] = 42
mpl.rcParams["font.family"] = "DejaVu Sans"

OUT_DIR = Path("/home/frank/projects/DFATT/paper/figures")
PREVIEW_DIR = Path("/home/frank/.gemini/antigravity/brain/1caeea96-b83e-4297-b6a1-6171a1a00abd/scratch/fig_previews")
CSV_PATH = Path("/home/frank/.gemini/antigravity/brain/1caeea96-b83e-4297-b6a1-6171a1a00abd/scratch/corpus_summary.csv")
JSON_PATH = Path("/home/frank/.gemini/antigravity/brain/1caeea96-b83e-4297-b6a1-6171a1a00abd/scratch/full_bench.json")

INK = "#14213d"
MUTED = "#3c4a63"
C_IO = "#e8ecf4"
C_C11 = "#fde4cc"
C_CPP = "#d8e4fc"
C_DOT = "#cef2ea"
C_WARN = "#fbe0e0"
C_SUB = "#f4f6fb"


def save_both(fig: plt.Figure, stem: str) -> None:
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    PREVIEW_DIR.mkdir(parents=True, exist_ok=True)
    fig.savefig(OUT_DIR / f"{stem}.pdf", bbox_inches="tight", pad_inches=0.08)
    fig.savefig(PREVIEW_DIR / f"{stem}.png", dpi=180, bbox_inches="tight", pad_inches=0.08)
    plt.close(fig)


def box(ax, x, y, w, h, title, sub="", fc=C_CPP, lw=1.3, ls="-", r=0.10, tsize=9.2, ssize=7.4):
    p = FancyBboxPatch(
        (x, y), w, h,
        boxstyle=f"round,pad=0,rounding_size={r}",
        facecolor=fc, edgecolor=INK, linewidth=lw, linestyle=ls, zorder=3
    )
    ax.add_patch(p)
    if sub:
        ax.text(x + w / 2, y + h * 0.65, title, ha="center", va="center",
                fontsize=tsize, fontweight="bold", color=INK, zorder=4)
        ax.text(x + w / 2, y + h * 0.28, sub, ha="center", va="center",
                fontsize=ssize, color=MUTED, zorder=4)
    else:
        ax.text(x + w / 2, y + h * 0.50, title, ha="center", va="center",
                fontsize=tsize, fontweight="bold", color=INK, zorder=4)
    return p


def arrow(ax, p1, p2, rad=0.0, ls="-", lw=1.3, label="", loff=(0.0, 0.16), lsize=7.4):
    a = FancyArrowPatch(
        posA=p1, posB=p2, arrowstyle="-|>", mutation_scale=11,
        linewidth=lw, linestyle=ls, color=INK,
        connectionstyle=f"arc3,rad={rad}", shrinkA=0, shrinkB=0, zorder=5
    )
    ax.add_patch(a)
    if label:
        ax.text((p1[0] + p2[0]) / 2 + loff[0], (p1[1] + p2[1]) / 2 + loff[1],
                label, ha="center", va="center", fontsize=lsize,
                fontstyle="italic", color=INK, zorder=6)


def fig1_pipeline() -> None:
    fig, ax = plt.subplots(figsize=(12.6, 3.8))
    ax.set_xlim(0, 12.6)
    ax.set_ylim(0, 3.8)
    ax.set_aspect("equal")
    ax.set_axis_off()

    outer = FancyBboxPatch(
        (2.05, 0.20), 10.35, 3.40,
        boxstyle="round,pad=0,rounding_size=0.16",
        facecolor="#fbfcff", edgecolor=INK, linewidth=1.2, linestyle=(0, (4, 3)), zorder=1
    )
    ax.add_patch(outer)
    ax.text(2.25, 3.38, "dfatt standalone binary (libdfatt_core + CLI11)",
            fontsize=8.3, fontweight="bold", color=MUTED, ha="left", va="center")

    box(ax, 0.15, 1.45, 1.50, 0.90, "lex.yy.c", "7 inline yy_* arrays", fc=C_IO)
    arrow(ax, (1.65, 1.90), (2.25, 1.90))

    box(ax, 2.25, 1.45, 1.65, 0.90, "extractor.c", "C11 Flex lexer", fc=C_C11)
    arrow(ax, (3.90, 1.90), (4.55, 1.90), label="callbacks", loff=(0, 0.18))

    box(ax, 4.55, 1.45, 1.75, 0.90, "flex_parser", "bounds & cycle check", fc=C_CPP)
    arrow(ax, (6.30, 1.90), (6.95, 1.90), label="FlexTables", loff=(0, 0.18))

    box(ax, 6.95, 2.15, 1.85, 0.85, "flex_adapter", "next_state_ec + other", fc=C_CPP)
    arrow(ax, (7.875, 2.15), (7.875, 1.65))
    box(ax, 6.95, 0.80, 1.85, 0.85, "optimizer", "-O0..-O3 (BFS + Moore)", fc=C_CPP)

    box(ax, 9.40, 2.35, 1.50, 0.80, "serializer", "table & numeric", fc=C_CPP)
    box(ax, 9.30, 1.40, 1.70, 0.65, "symbol_table.hpp", "257 static labels", fc=C_IO, tsize=8.2, ssize=7.0)
    box(ax, 9.40, 0.38, 1.50, 0.80, "dot_exporter", "range compression", fc=C_DOT)

    arrow(ax, (10.15, 2.05), (10.15, 2.35), ls=(0, (3, 2)), lw=1.0)
    arrow(ax, (10.15, 1.40), (10.15, 1.18), ls=(0, (3, 2)), lw=1.0)

    arrow(ax, (8.80, 1.38), (9.40, 2.65), rad=-0.10)
    arrow(ax, (8.80, 1.05), (9.40, 0.78), rad=0.08)

    box(ax, 11.25, 2.72, 1.00, 0.62, "stdout", "table", fc=C_IO, tsize=8.5, ssize=7.0)
    box(ax, 11.25, 1.92, 1.00, 0.62, "tt.txt", "-o numeric", fc=C_IO, tsize=8.5, ssize=7.0)
    box(ax, 11.25, 0.47, 1.00, 0.62, "graph.dot", "-g DOT", fc=C_IO, tsize=8.5, ssize=7.0)

    arrow(ax, (10.90, 2.85), (11.25, 3.00))
    arrow(ax, (10.90, 2.58), (11.25, 2.24))
    arrow(ax, (10.90, 0.78), (11.25, 0.78))

    save_both(fig, "fig1_pipeline")


def fig2_flex_lookup_worked() -> None:
    fig, ax = plt.subplots(figsize=(13.0, 4.4))
    ax.set_xlim(0, 13.0)
    ax.set_ylim(0, 4.4)
    ax.set_aspect("equal")
    ax.set_axis_off()

    # Top panel: annotated arrays for 01_ab ("ab")
    ax.text(0.15, 4.15, "Compressed Tables for Pattern \"ab\"  (numecs = 3:  ec['a']=2, ec['b']=3, ec[other]=1;   yy_meta = [0, 1, 1, 2])",
            fontsize=9.3, fontweight="bold", color=INK)

    idx_labels = ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9"]
    roles = ["sent.", "start", "BOL", "EOB", "ECHO", "'a'", "\"ab\"", "jam", "tmpl 1", "tmpl 2"]
    role_colors = [C_IO, "#c7eed4", "#e3f2fd", "#fff3cd", C_IO, C_CPP, "#c7eed4", C_WARN, C_C11, C_C11]
    yy_acc = ["0", "0", "0", "3", "2", "2", "1", "0", "—", "—"]
    yy_bas = ["0", "4", "3", "4", "7", "0", "7", "7", "0", "1"]
    yy_def = ["0", "8", "8", "7", "7", "9", "7", "0", "7", "7"]

    x0 = 1.25
    cw = 0.55
    rh = 0.34
    rows = [("Role", roles), ("State s", idx_labels), ("yy_accept", yy_acc), ("yy_base", yy_bas), ("yy_def", yy_def)]
    for r_i, (rname, vals) in enumerate(rows):
        ry = 3.55 - r_i * rh
        ax.text(x0 - 0.12, ry + rh / 2, rname, ha="right", va="center", fontsize=8.0, fontweight="bold", color=INK)
        for c_i, val in enumerate(vals):
            fc = role_colors[c_i] if r_i <= 1 else ("#f8f9fc" if c_i < 8 else "#fff6ee")
            rect = Rectangle((x0 + c_i * cw, ry), cw, rh, facecolor=fc, edgecolor=INK, linewidth=0.9)
            ax.add_patch(rect)
            fw = "bold" if r_i == 1 else "normal"
            fs = 7.1 if r_i == 0 else 8.0
            ax.text(x0 + (c_i + 0.5) * cw, ry + rh / 2, val, ha="center", va="center", fontsize=fs, fontweight=fw, color=INK)

    # Bracket showing |yy_accept|=8 vs |yy_base|=10
    ax.plot([x0 + 8 * cw, x0 + 8 * cw], [2.10, 3.95], color="#b02a37", lw=1.6, ls="--")
    ax.text(x0 + 4 * cw, 1.97, "Indices 0..7:  |yy_accept| = 8  (retained at -O1)",
            ha="center", va="top", fontsize=7.6, color=INK, fontweight="bold")
    ax.text(x0 + 9 * cw, 1.97, "8..9: templates\n(dropped at -O1)",
            ha="center", va="top", fontsize=7.3, color="#b02a37", fontweight="bold")

    # Right top: yy_nxt and yy_chk (indices 0..10)
    nx0 = 7.85
    ncw = 0.43
    nxt_idx = [str(i) for i in range(11)]
    yy_nxt = ["0", "4", "4", "6", "7", "5", "5", "3", "7", "7", "7"]
    yy_chk = ["0", "8", "8", "9", "3", "2", "1", "7", "7", "7", "7"]
    ax.text(nx0, 3.74, "Packed Transition / Check Arrays (indices 0..10):", fontsize=8.3, fontweight="bold", color=INK)
    for r_i, (rname, vals) in enumerate([("idx", nxt_idx), ("yy_nxt", yy_nxt), ("yy_chk", yy_chk)]):
        ry = 3.21 - r_i * rh
        ax.text(nx0 - 0.12, ry + rh / 2, rname, ha="right", va="center", fontsize=7.8, fontweight="bold", color=INK)
        for c_i, val in enumerate(vals):
            hi = "#d8f3dc" if c_i == 6 else ("#fde4cc" if c_i == 2 else "#f8f9fc")
            if r_i == 0:
                hi = C_IO
            rect = Rectangle((nx0 + c_i * ncw, ry), ncw, rh, facecolor=hi, edgecolor=INK, linewidth=0.9)
            ax.add_patch(rect)
            ax.text(nx0 + (c_i + 0.5) * ncw, ry + rh / 2, val, ha="center", va="center", fontsize=7.8,
                    fontweight=("bold" if r_i == 0 else "normal"), color=INK)

    # Bottom worked traces
    box(ax, 0.15, 0.18, 6.10, 1.32,
        "Trace A — Direct Hit:  next_state(s = 1, 'a')   [ec = 2]",
        "1. Probe idx = yy_base[1] + 2 = 4 + 2 = 6;  yy_chk[6] == 1  (0 fallbacks)\n"
        "2. Return yy_nxt[6] = 5   (state 5: matched prefix 'a')",
        fc="#eef7f0", tsize=8.5, ssize=7.3)

    box(ax, 6.45, 0.18, 6.35, 1.32,
        "Trace B — Template Fallback:  next_state(s = 1, 'b')   [ec = 3]",
        "1. Probe idx = yy_base[1] + 3 = 7;  yy_chk[7] = 7 != 1  ->  s = yy_def[1] = 8\n"
        "2. s >= 8 (template): remap c = yy_meta[3] = 2;  yy_chk[2] == 8 -> yy_nxt[2] = 4",
        fc="#fff5eb", tsize=8.5, ssize=7.3)

    save_both(fig, "fig2_flex_lookup_worked")


def draw_mini_dfa(ax, x0, y0, w, h, title, nodes, edges, start_node=1):
    panel = FancyBboxPatch((x0, y0), w, h, boxstyle="round,pad=0,rounding_size=0.10",
                           facecolor="#fbfcff", edgecolor=INK, linewidth=1.1)
    ax.add_patch(panel)
    ax.text(x0 + w / 2, y0 + h - 0.22, title, ha="center", va="center",
            fontsize=8.5, fontweight="bold", color=INK)

    r = 0.19
    for nid, (nx, ny, kind, sub) in nodes.items():
        px, py = x0 + nx, y0 + ny
        fc = "#c7eed4" if kind in ("start", "accept_start") else (
            C_C11 if kind == "tmpl" else (C_WARN if kind == "jam" else C_CPP))
        if kind in ("accept", "accept_start"):
            ax.add_patch(Circle((px, py), r * 1.22, facecolor="white", edgecolor=INK, lw=1.1, zorder=3))
        ax.add_patch(Circle((px, py), r, facecolor=fc, edgecolor=INK, lw=1.1, zorder=4))
        ax.text(px, py, str(nid), ha="center", va="center", fontsize=8.0, fontweight="bold", color=INK, zorder=5)
        if sub:
            if kind in ("accept", "accept_start"):
                ax.text(px + r * 1.32, py + 0.05, sub, ha="left", va="center", fontsize=6.6, color=MUTED, zorder=5)
            else:
                ax.text(px, py - r - 0.09, sub, ha="center", va="top", fontsize=6.6, color=MUTED, zorder=5)

    sx, sy, _, _ = nodes[start_node]
    arrow(ax, (x0 + sx - 0.46, y0 + sy), (x0 + sx - r, y0 + sy), lw=1.2)

    for u, v, lbl, rad, loff in edges:
        ux, uy, _, _ = nodes[u]
        vx, vy, _, _ = nodes[v]
        if u == v:
            p1 = (x0 + ux + r * 0.85, y0 + uy + 0.09)
            p2 = (x0 + ux + r * 0.85, y0 + uy - 0.09)
            arrow(ax, p1, p2, rad=-1.5, lw=1.0, label=lbl, loff=(0.24, 0.0), lsize=6.8)
        else:
            dx, dy = vx - ux, vy - uy
            dist = max(1e-6, (dx * dx + dy * dy) ** 0.5)
            rv = r * 1.24 if nodes[v][2] in ("accept", "accept_start") else r
            p1 = (x0 + ux + r * dx / dist, y0 + uy + r * dy / dist)
            p2 = (x0 + vx - rv * dx / dist, y0 + vy - rv * dy / dist)
            arrow(ax, p1, p2, rad=rad, lw=1.0, label=lbl, loff=loff, lsize=6.8)


def fig3_opt_levels_dfa() -> None:
    fig, ax = plt.subplots(figsize=(12.8, 3.55))
    ax.set_xlim(0, 12.8)
    ax.set_ylim(0, 3.55)
    ax.set_aspect("equal")
    ax.set_axis_off()

    # Panel 1: -O0 (9 states)
    n_o0 = {
        1: (0.58, 2.35, "start", ""),
        5: (1.45, 2.75, "norm", "'a'"),
        6: (2.35, 2.75, "accept", "R1"),
        4: (1.45, 1.85, "norm", "ECHO"),
        7: (2.35, 1.85, "jam", "jam"),
        2: (0.58, 1.00, "norm", "BOL"),
        3: (1.25, 1.00, "norm", "EOB"),
        8: (1.95, 1.00, "tmpl", "tmpl"),
        9: (2.62, 1.00, "tmpl", "tmpl"),
    }
    e_o0 = [
        (1, 5, "a", 0.08, (-0.05, 0.14)),
        (5, 6, "b", 0.0, (0.0, 0.14)),
        (1, 4, "b,oth", -0.08, (-0.12, -0.15)),
        (4, 7, "*", 0.0, (0.0, -0.13)),
        (5, 7, "a,oth", 0.0, (-0.16, -0.08)),
        (6, 7, "*", 0.0, (0.11, 0.02)),
        (7, 7, "*", 0.0, (0.24, 0.0)),
    ]
    draw_mini_dfa(ax, 0.05, 0.10, 3.05, 3.35, "-O0: 9 states (+2 templates)", n_o0, e_o0)

    # Panel 2: -O1 (7 states)
    n_o1 = {k: v for k, v in n_o0.items() if k <= 7}
    draw_mini_dfa(ax, 3.25, 0.10, 3.05, 3.35, "-O1: 7 states (templates removed)", n_o1, e_o0)

    # Panel 3: -O2 (5 states, renumbered 1..5)
    n_o2 = {
        1: (0.58, 2.15, "start", ""),
        3: (1.45, 2.68, "norm", "'a'"),
        4: (2.35, 2.68, "accept", "R1"),
        2: (1.45, 1.45, "norm", "ECHO"),
        5: (2.35, 1.45, "jam", "jam"),
    }
    e_o2 = [
        (1, 3, "a", 0.08, (-0.05, 0.15)),
        (3, 4, "b", 0.0, (0.0, 0.14)),
        (1, 2, "b,oth", -0.08, (-0.12, -0.16)),
        (2, 5, "*", 0.0, (0.0, -0.14)),
        (3, 5, "a,oth", 0.0, (-0.16, -0.08)),
        (4, 5, "*", 0.0, (0.11, 0.02)),
        (5, 5, "*", 0.0, (0.24, 0.0)),
    ]
    draw_mini_dfa(ax, 6.45, 0.10, 3.05, 3.35, "-O2: 5 states (BFS pruned)", n_o2, e_o2)

    # Panel 4: -O3 (3 states, ECHO+jam merged into implicit dead 0, 'other' dropped)
    n_o3 = {
        1: (0.65, 1.85, "start", ""),
        2: (1.55, 1.85, "norm", "'a'"),
        3: (2.42, 1.85, "accept", "R1"),
    }
    e_o3 = [
        (1, 2, "a", 0.0, (0.0, 0.16)),
        (2, 3, "b", 0.0, (0.0, 0.16)),
    ]
    draw_mini_dfa(ax, 9.65, 0.10, 3.05, 3.35, "-O3: 3 states (Moore minimal)", n_o3, e_o3)
    ax.text(11.17, 0.78, "ECHO + jam merged into dead 0;\nunused 'other' column dropped",
            ha="center", va="center", fontsize=7.2, color=MUTED, fontstyle="italic")

    save_both(fig, "fig3_opt_levels_dfa")


def fig4_architecture_evolution() -> None:
    fig, ax = plt.subplots(figsize=(13.1, 3.7))
    ax.set_xlim(0, 13.1)
    ax.set_ylim(0, 3.7)
    ax.set_aspect("equal")
    ax.set_axis_off()

    phases = [
        (2.55, "Phase I — Shell & Full Per-Run Recompilation",
         "Oct–Dec 2026 (commits 31250be..25e2848)",
         [("scanner.l", C_IO), ("flex", C_C11), ("table_lexer", C_C11),
          ("dfa_table.hpp", C_IO), ("g++ (all C++)", C_WARN), ("tt.txt + TSV", C_IO), ("plot.py -> PNG", C_DOT)]),
        (1.35, "Phase II — Python Package & Split Static/Dynamic Make Objects",
         "Dec 2026 (commits 556ace6..985d6fd)",
         [("scanner.l", C_IO), ("dfatt (Python)", C_DOT), ("table_lexer", C_C11),
          ("flex_table.hpp", C_IO), ("make (1 .o + link)", C_WARN), ("tt.txt", C_IO), ("plot.py -> PNG", C_DOT)]),
        (0.15, "Phase III — Standalone Zero-Dependency C++17 Binary (CMake)",
         "Dec 2026 (commits 2be65d4..f5f2aea)",
         [("lex.yy.c", C_IO), ("extractor.c", C_C11), ("flex_parser", C_CPP),
          ("flex_adapter", C_CPP), ("optimizer (-O0..3)", C_CPP), ("stdout / -o", C_IO), ("dot_exporter", C_DOT)]),
    ]

    for y0, title, meta, steps in phases:
        band = FancyBboxPatch((0.10, y0), 12.90, 1.02, boxstyle="round,pad=0,rounding_size=0.10",
                              facecolor="#fafbfe", edgecolor=INK, linewidth=1.0)
        ax.add_patch(band)
        ax.text(0.25, y0 + 0.83, title, fontsize=8.4, fontweight="bold", color=INK, va="center")
        ax.text(12.82, y0 + 0.83, meta, fontsize=7.5, color=MUTED, va="center", ha="right")

        bw = 1.56
        gap = 0.24
        sx = 0.26
        for i, (lbl, col) in enumerate(steps):
            bx = sx + i * (bw + gap)
            box(ax, bx, y0 + 0.12, bw, 0.50, lbl, fc=col, tsize=7.3, lw=1.0, r=0.07)
            if i + 1 < len(steps):
                arrow(ax, (bx + bw, y0 + 0.37), (bx + bw + gap, y0 + 0.37), lw=1.0)

    save_both(fig, "fig4_architecture_evolution")


def fig5_benchmarks() -> None:
    rows = list(csv.DictReader(CSV_PATH.open()))
    bdata = json.load(JSON_PATH.open())["benchmarks"]
    by_sc: dict[str, dict] = {}
    for b in bdata:
        fam, sc = b["name"].split("/", 1)
        by_sc.setdefault(sc, {})[fam] = b

    selected = [
        ("01_ab", "01_ab"),
        ("05_atoz", "05_atoz"),
        ("06_complex_alt", "06_alt"),
        ("10_alnum_plus", "10_alnum"),
        ("15_json_lexer", "15_json"),
        ("16_c_subset_lexer", "16_c_sub"),
        ("17_sql_keywords", "17_sql"),
        ("18_http_headers", "18_http"),
        ("19_ipv4_url", "19_url"),
        ("20_nfa_blowup_nth", "20_nth"),
    ]
    rmap = {r["scanner"]: r for r in rows}

    labels = [short for _, short in selected]
    comp_ratios = [float(rmap[k]["flex_compression_ratio"]) for k, _ in selected]
    flex_mbs = [by_sc[k]["Lookup_FlexCompressed"]["items_per_second"] / 1e6 for k, _ in selected]
    dense_mbs = [by_sc[k]["Lookup_Dense256"]["items_per_second"] / 1e6 for k, _ in selected]
    s_o0 = [int(rmap[k]["states_O0"]) for k, _ in selected]
    s_o1 = [int(rmap[k]["states_O1"]) for k, _ in selected]
    s_o2 = [int(rmap[k]["states_O2"]) for k, _ in selected]
    s_o3 = [int(rmap[k]["states_O3"]) for k, _ in selected]

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12.6, 4.1))
    x = np.arange(len(labels))
    w = 0.36

    # Panel (a): Lookup throughput + compression ratio overlay
    ax1.bar(x - w / 2, flex_mbs, w, label="Flex compressed loop", color="#457b9d", edgecolor=INK, lw=0.8)
    ax1.bar(x + w / 2, dense_mbs, w, label="Dense 256x|Q| table", color="#a8dadc", edgecolor=INK, lw=0.8)
    ax1.set_ylabel("Lookup Throughput (MB/s)", fontsize=9.0, fontweight="bold", color=INK)
    ax1.set_xticks(x)
    ax1.set_xticklabels(labels, rotation=32, ha="right", fontsize=8.0)
    ax1.set_title("(a) Per-Byte Lookup Speed vs. Space Compression", fontsize=9.5, fontweight="bold", color=INK)
    ax1.grid(axis="y", linestyle=":", alpha=0.5)

    ax1.set_ylim(0, 1250)
    ax1_r = ax1.twinx()
    ax1_r.plot(x, comp_ratios, color="#d62828", marker="o", lw=1.6, markersize=4.5, label="Space compression (x)")
    ax1_r.set_ylabel("Space Compression Factor (Dense / Flex)", fontsize=8.6, fontweight="bold", color="#b02a37")
    ax1_r.set_ylim(0, 56)

    h1, l1 = ax1.get_legend_handles_labels()
    h2, l2 = ax1_r.get_legend_handles_labels()
    ax1.legend(h1 + h2, l1 + l2, loc="upper right", fontsize=7.3, framealpha=0.94)

    # Panel (b): State count reduction across -O0, -O1, -O2, -O3
    bw = 0.20
    ax2.bar(x - 1.5 * bw, s_o0, bw, label="-O0 (|yy_base|-1)", color="#e9ecef", edgecolor=INK, lw=0.7)
    ax2.bar(x - 0.5 * bw, s_o1, bw, label="-O1 (|yy_accept|-1)", color="#ffe5d9", edgecolor=INK, lw=0.7)
    ax2.bar(x + 0.5 * bw, s_o2, bw, label="-O2 (BFS reachable)", color="#a8dadc", edgecolor=INK, lw=0.7)
    ax2.bar(x + 1.5 * bw, s_o3, bw, label="-O3 (Moore minimal)", color="#1d3557", edgecolor=INK, lw=0.7)
    ax2.set_ylabel("Emitted Automaton States", fontsize=9.0, fontweight="bold", color=INK)
    ax2.set_xticks(x)
    ax2.set_xticklabels(labels, rotation=32, ha="right", fontsize=8.0)
    ax2.set_title("(b) State Reduction Across Optimization Levels", fontsize=9.5, fontweight="bold", color=INK)
    ax2.grid(axis="y", linestyle=":", alpha=0.5)
    ax2.legend(loc="upper left", fontsize=7.5, framealpha=0.92)

    fig.tight_layout(pad=1.2)
    save_both(fig, "fig5_benchmarks")


if __name__ == "__main__":
    fig1_pipeline()
    fig2_flex_lookup_worked()
    fig3_opt_levels_dfa()
    fig4_architecture_evolution()
    fig5_benchmarks()
    print("Generated all 5 vector PDF figures in", OUT_DIR)
