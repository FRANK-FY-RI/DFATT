from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path

from dfatt.config import DFATTError

_ASCII_CONTROL_NAMES = (
    "NUL", "SOH", "STX", "ETX", "EOT", "ENQ", "ACK", "BEL",
    "BS",  "TAB", "LF",  "VT",  "FF",  "CR",  "SO",  "SI",
    "DLE", "DC1", "DC2", "DC3", "DC4", "NAK", "SYN", "ETB",
    "CAN", "EM",  "SUB", "ESC", "FS",  "GS",  "RS",  "US",
)


def _build_symbol_names() -> dict[int, str]:
    names: dict[int, str] = {i: name for i, name in enumerate(_ASCII_CONTROL_NAMES)}
    names[32] = "SP"
    for i in range(33, 127):
        names[i] = chr(i)
    names[127] = "DEL"
    for i in range(128, 256):
        names[i] = f"0x{i:02X}"
    names[256] = "other"
    return names


SYMBOL_NAMES: dict[int, str] = _build_symbol_names()


@dataclass(frozen=True)
class TransitionTable:
    num_states: int
    symbols: list[int]
    states: list[str]
    edges: list[tuple[str, str, int]]  # (src_state, dst_state, symbol_code)
    start_state: str
    final_states: set[str]


def parse_transition_table(path: Path) -> TransitionTable:
    if not path.is_file():
        raise DFATTError(f"Transition table file not found: {path}")

    lines = path.read_text(encoding="utf-8").splitlines()
    if len(lines) < 3:
        raise DFATTError(f"Malformed transition table: {path}")

    num_states = int(lines[0].strip())
    num_symbols = int(lines[1].strip())
    symbols = [int(v) for v in lines[2].split()]

    if len(symbols) != num_symbols:
        raise DFATTError(
            f"Expected {num_symbols} symbols in header, found {len(symbols)}"
        )

    states: list[str] = []
    edges: list[tuple[str, str, int]] = []

    row_start = 3
    row_end = row_start + num_states
    if len(lines) < row_end:
        raise DFATTError(
            f"Expected {num_states} state rows, found {len(lines) - row_start}"
        )

    for row in lines[row_start:row_end]:
        cols = row.split()
        src = cols[0]
        states.append(src)
        for sym_idx in range(num_symbols):
            edges.append((src, cols[sym_idx + 1], symbols[sym_idx]))

    start_tokens = lines[row_end].split() if len(lines) > row_end else []
    final_tokens = lines[row_end + 1].split() if len(lines) > row_end + 1 else []

    if start_tokens:
        start_state = start_tokens[0]
    elif states:
        start_state = states[0]
    else:
        raise DFATTError("Transition table contains no states.")

    return TransitionTable(
        num_states=num_states,
        symbols=symbols,
        states=states,
        edges=edges,
        start_state=start_state,
        final_states=set(final_tokens),
    )