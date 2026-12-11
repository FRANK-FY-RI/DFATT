from __future__ import annotations

import argparse
import sys
from pathlib import Path
from typing import Sequence

from dfatt.config import DFATTError, PipelineConfig
from dfatt.pipeline import run_pipeline


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="dfatt",
        description=(
            "Extract, optimize, and visualize deterministic finite automata "
            "from Flex-generated lexical scanners."
        ),
    )

    parser.add_argument("input", type=Path, help="Input Flex (.l) file")
    parser.add_argument(
        "-O",
        dest="opt_level",
        choices=[0, 1, 2, 3],
        type=int,
        default=0,
        help="Optimization level (default: -O0)",
    )
    parser.add_argument(
        "-g",
        "--graph",
        type=Path,
        default=None,
        help="Optional graph output path (e.g., build/graph.png)",
    )
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=None,
        help="Optional transition-table output path",
    )
    parser.add_argument(
        "-v",
        "--verbose",
        action="store_true",
        help="Show extra pipeline information",
    )

    return parser


def main(argv: Sequence[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    config = PipelineConfig(
        input_file=args.input,
        opt_level=args.opt_level,
        table_output=args.output,
        graph_output=args.graph,
        verbose=args.verbose,
    )

    try:
        formatted_table = run_pipeline(config)
    except DFATTError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    if formatted_table:
        print(formatted_table, end="")

    return 0