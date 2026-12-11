import argparse

def build_parser() -> argparse.ArgumentParser:

    parser = argparse.ArgumentParser(description="Extract, optimize, and visualize deterministic finite automata from Flex-generated lexical scanners.")

    parser.add_argument("input", help="Input Flex (.l) file")

    parser.add_argument(
        "-O",
        choices=[0, 1, 2, 3],
        type=int,
        default=0,
        help="Optimization level (default: -O0)"
    )
    
    parser.add_argument(
        "-g",
        "--graph",
        help="Optional graph output"
    )
    
    parser.add_argument(
        "-o",
        "--output",
        help="Optional transition-table output"
    )
    
    parser.add_argument(
        "-v",
        "--verbose",
        help="Show extra pipeline information",
        action="store_true"
    )

    return parser

def main() -> int:
    parser = build_parser()
    args = parser.parse_args()
    return 0

