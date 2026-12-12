from __future__ import annotations

import math
from pathlib import Path

import matplotlib.pyplot as plt
import networkx as nx
from matplotlib.patches import Circle, FancyArrowPatch
from matplotlib.path import Path as MplPath

from dfatt.config import DFATTError
from dfatt.models import TransitionTable

STATE_RADIUS = 0.32
FINAL_RING_RADIUS = STATE_RADIUS * 1.18
START_COLOR = "#b7e4c7"
STATE_COLOR = "#cfe8fc"

_CHAR_CLASS_ESCAPES = {
    "\\": r"\\",
    "-": r"\-",
    "]": r"\]",
    "[": r"\[",
    "^": r"\^",
    ",": r"\,",
}


def _symbol_category(code: int) -> str:
    if 33 <= code <= 126:
        return "printable"
    if 128 <= code <= 255:
        return "high"
    if 0 <= code <= 31:
        return "control"
    if code in (32, 127):
        return "special_ascii"
    return "other"


def _escape_char_class(text: str) -> str:
    if len(text) == 1:
        return _CHAR_CLASS_ESCAPES.get(text, text)
    return text


def _format_symbol_in_class(code: int, symbol_names: dict[int, str]) -> str:
    return _escape_char_class(symbol_names.get(code, str(code)))


def format_edge_label(
    sym_codes: list[int] | tuple[int, ...] | set[int],
    symbol_names: dict[int, str],
) -> str:
    unique_codes = sorted(set(sym_codes))
    if not unique_codes:
        return ""
    if len(unique_codes) == 1:
        code = unique_codes[0]
        return symbol_names.get(code, str(code))

    parts: list[str] = []
    i = 0
    n = len(unique_codes)
    while i < n:
        start = unique_codes[i]
        cat = _symbol_category(start)

        if cat in ("printable", "high", "control"):
            end = start
            while (
                i + 1 < n
                and unique_codes[i + 1] == end + 1
                and _symbol_category(unique_codes[i + 1]) == cat
            ):
                i += 1
                end = unique_codes[i]

            run_len = end - start + 1
            if cat == "control":
                if run_len >= 3:
                    parts.append(f"0x{start:02X}-0x{end:02X}")
                else:
                    for c in range(start, end + 1):
                        parts.append(_format_symbol_in_class(c, symbol_names))
            elif run_len >= 2:
                s_tok = _format_symbol_in_class(start, symbol_names)
                e_tok = _format_symbol_in_class(end, symbol_names)
                parts.append(f"{s_tok}-{e_tok}")
            else:
                parts.append(_format_symbol_in_class(start, symbol_names))
        else:
            parts.append(_format_symbol_in_class(start, symbol_names))

        i += 1

    return "[" + ",".join(parts) + "]"


def build_graph(
    table: TransitionTable, symbol_names: dict[int, str]
) -> nx.DiGraph:
    graph = nx.DiGraph()
    graph.add_nodes_from(table.states)
    graph.add_node(table.start_state)
    graph.add_nodes_from(table.final_states)

    edge_symbols: dict[tuple[str, str], list[int]] = {}
    for src, dst, sym_code in table.edges:
        edge_symbols.setdefault((src, dst), []).append(sym_code)

    for (src, dst), codes in edge_symbols.items():
        graph.add_edge(src, dst, label=format_edge_label(codes, symbol_names))

    return graph


def compute_layout(graph: nx.DiGraph) -> dict[str, tuple[float, float]]:
    try:
        from networkx.drawing.nx_agraph import graphviz_layout

        raw = graphviz_layout(
            graph,
            prog="dot",
            args="-Grankdir=LR -Gnodesep=0.8 -Granksep=1.2",
        )
    except Exception:
        try:
            raw = nx.kamada_kawai_layout(graph)
        except Exception:
            raw = nx.circular_layout(graph)

    nodes = list(raw)
    pts = {n: (float(raw[n][0]), float(raw[n][1])) for n in nodes}

    min_dist: float | None = None
    for i in range(len(nodes)):
        for j in range(i + 1, len(nodes)):
            d = math.dist(pts[nodes[i]], pts[nodes[j]])
            if d > 1e-9 and (min_dist is None or d < min_dist):
                min_dist = d

    target = 1.8
    scale = target / min_dist if min_dist else 1.0
    return {n: (p[0] * scale, p[1] * scale) for n, p in pts.items()}


def _angle_diff(a: float, b: float) -> float:
    d = (a - b) % (2 * math.pi)
    return min(d, 2 * math.pi - d)


def _outward_angle(
    node: str, pos: dict[str, tuple[float, float]], cx: float, cy: float
) -> float:
    x, y = pos[node]
    if math.hypot(x - cx, y - cy) < 1e-9:
        return math.pi / 2
    return math.atan2(y - cy, x - cx)


def _free_angle(
    graph: nx.DiGraph,
    node: str,
    pos: dict[str, tuple[float, float]],
    cx: float,
    cy: float,
    extra_blocked: tuple[float, ...] = (),
) -> float:
    x, y = pos[node]
    blocked = list(extra_blocked)
    for other in set(graph.successors(node)) | set(graph.predecessors(node)):
        if other != node:
            ox, oy = pos[other]
            blocked.append(math.atan2(oy - y, ox - x))

    out = _outward_angle(node, pos, cx, cy)
    if not blocked:
        return out

    best, best_score = out, -1.0
    for k in range(24):
        angle = 2 * math.pi * k / 24
        score = min(_angle_diff(angle, b) for b in blocked) - 0.02 * _angle_diff(
            angle, out
        )
        if score > best_score:
            best, best_score = angle, score
    return best


def render_dfa(
    table: TransitionTable,
    symbol_names: dict[int, str],
    output_path: Path,
    dpi: int = 300,
) -> None:
    graph = build_graph(table, symbol_names)
    if not graph.nodes:
        raise DFATTError("Cannot render an empty DFA.")

    pos = compute_layout(graph)
    xs = [p[0] for p in pos.values()]
    ys = [p[1] for p in pos.values()]
    cx, cy = sum(xs) / len(xs), sum(ys) / len(ys)

    margin = 1.8
    x_min, x_max = min(xs) - margin, max(xs) + margin
    y_min, y_max = min(ys) - margin, max(ys) + margin

    span = max(x_max - x_min, y_max - y_min)
    inch_per_unit = min(1.0, 30.0 / span) if span > 0 else 1.0
    fig_w = max(6.0, (x_max - x_min) * inch_per_unit)
    fig_h = max(5.0, (y_max - y_min) * inch_per_unit)

    fig, ax = plt.subplots(figsize=(fig_w, fig_h))
    try:
        ax.set_xlim(x_min, x_max)
        ax.set_ylim(y_min, y_max)
        ax.set_aspect("equal")
        ax.set_axis_off()

        nodelist = list(graph.nodes())
        cmap = plt.get_cmap("tab10")
        node_color = {n: cmap(i % 10) for i, n in enumerate(nodelist)}

        def radius_of(node: str) -> float:
            return FINAL_RING_RADIUS if node in table.final_states else STATE_RADIUS

        start_angle = _free_angle(graph, table.start_state, pos, cx, cy)
        loop_angle: dict[str, float] = {}
        for n in nodelist:
            if graph.has_edge(n, n):
                blocked = (start_angle,) if n == table.start_state else ()
                loop_angle[n] = _free_angle(graph, n, pos, cx, cy, blocked)

        circles: dict[str, Circle] = {}
        for n in nodelist:
            x, y = pos[n]
            outer = None
            if n in table.final_states:
                outer = Circle(
                    (x, y), FINAL_RING_RADIUS, fc="white", ec="black", lw=1.5, zorder=2
                )
                ax.add_patch(outer)
            inner = Circle(
                (x, y),
                STATE_RADIUS,
                fc=START_COLOR if n == table.start_state else STATE_COLOR,
                ec="black",
                lw=1.5,
                zorder=3,
            )
            ax.add_patch(inner)
            circles[n] = outer if outer is not None else inner
            ax.text(
                x, y, str(n), ha="center", va="center", fontsize=11, fontweight="bold", zorder=5
            )

        def draw_label(lx: float, ly: float, text: str, color) -> None:
            ax.text(
                lx,
                ly,
                text,
                ha="center",
                va="center",
                fontsize=9,
                color=color,
                zorder=4,
                parse_math=False,
                bbox=dict(boxstyle="round,pad=0.15", fc="white", ec="none", alpha=0.9),
            )

        for u, v, data in graph.edges(data=True):
            col = node_color[u]
            label = data["label"]

            if u == v:
                theta = loop_angle[u]
                x, y = pos[u]
                r = radius_of(u)
                spread = math.radians(28)
                p0 = (
                    x + r * math.cos(theta + spread * 0.9),
                    y + r * math.sin(theta + spread * 0.9),
                )
                p3 = (
                    x + r * math.cos(theta - spread * 0.9),
                    y + r * math.sin(theta - spread * 0.9),
                )
                p1 = (
                    x + r * 2.6 * math.cos(theta + spread * 1.6),
                    y + r * 2.6 * math.sin(theta + spread * 1.6),
                )
                p2 = (
                    x + r * 2.6 * math.cos(theta - spread * 1.6),
                    y + r * 2.6 * math.sin(theta - spread * 1.6),
                )
                bezier = MplPath(
                    [p0, p1, p2, p3],
                    [MplPath.MOVETO, MplPath.CURVE4, MplPath.CURVE4, MplPath.CURVE4],
                )
                ax.add_patch(
                    FancyArrowPatch(
                        path=bezier,
                        arrowstyle="-|>",
                        mutation_scale=16,
                        lw=1.6,
                        color=col,
                        zorder=1,
                    )
                )
                draw_label(
                    x + (r * 1.3 + 0.2) * math.cos(theta),
                    y + (r * 1.3 + 0.2) * math.sin(theta),
                    label,
                    col,
                )
                continue

            rad = 0.3 if graph.has_edge(v, u) else 0.0
            (x1, y1), (x2, y2) = pos[u], pos[v]
            ax.add_patch(
                FancyArrowPatch(
                    posA=(x1, y1),
                    posB=(x2, y2),
                    patchA=circles[u],
                    patchB=circles[v],
                    arrowstyle="-|>",
                    mutation_scale=16,
                    lw=1.6,
                    color=col,
                    connectionstyle=f"arc3,rad={rad}",
                    shrinkA=0,
                    shrinkB=0,
                    zorder=1,
                )
            )
            dx, dy = x2 - x1, y2 - y1
            lx = (x1 + x2) / 2 + 0.5 * rad * dy
            ly = (y1 + y2) / 2 - 0.5 * rad * dx
            draw_label(lx, ly, label, col)

        sx, sy = pos[table.start_state]
        r = radius_of(table.start_state)
        tail = (
            sx + (r + 1.0) * math.cos(start_angle),
            sy + (r + 1.0) * math.sin(start_angle),
        )
        head = (
            sx + r * math.cos(start_angle),
            sy + r * math.sin(start_angle),
        )
        ax.add_patch(
            FancyArrowPatch(
                posA=tail,
                posB=head,
                arrowstyle="-|>",
                mutation_scale=18,
                lw=2.2,
                color="black",
                zorder=4,
            )
        )
        ax.text(
            tail[0] + 0.28 * math.cos(start_angle),
            tail[1] + 0.28 * math.sin(start_angle),
            "start",
            ha="center",
            va="center",
            fontsize=9,
            color="dimgray",
        )

        output_path.parent.mkdir(parents=True, exist_ok=True)
        fig.savefig(output_path, dpi=dpi, bbox_inches="tight")
    finally:
        plt.close(fig)