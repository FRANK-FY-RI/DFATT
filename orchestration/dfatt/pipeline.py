from __future__ import annotations

import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import BinaryIO, Sequence

from dfatt.config import DFATTError, PipelineConfig, ProjectPaths, ToolExecutionError
from dfatt.models import load_symbol_names, parse_transition_table


def _log(message: str, verbose: bool) -> None:
    if verbose:
        print(f"[dfatt] {message}", file=sys.stderr)


def _run_tool(
    cmd: Sequence[str],
    *,
    error_context: str,
    cwd: Path | None = None,
    stdin: BinaryIO | None = None,
    stdout: BinaryIO | int | None = None,
    verbose: bool = False,
) -> subprocess.CompletedProcess[str] | subprocess.CompletedProcess[bytes]:
    _log(f"Running: {' '.join(cmd)}", verbose)
    capture = stdout is None and not verbose

    try:
        return subprocess.run(
            list(cmd),
            cwd=cwd,
            stdin=stdin,
            stdout=subprocess.PIPE if capture else stdout,
            stderr=subprocess.PIPE if not verbose else None,
            text=(stdout is None),
            check=True,
        )
    except FileNotFoundError as exc:
        raise ToolExecutionError(
            f"{error_context}: executable '{cmd[0]}' not found in PATH"
        ) from exc
    except subprocess.CalledProcessError as exc:
        detail = ""
        if exc.stderr:
            raw = (
                exc.stderr.decode("utf-8", errors="replace")
                if isinstance(exc.stderr, bytes)
                else exc.stderr
            )
            detail = f"\n{raw.strip()}"
        raise ToolExecutionError(
            f"{error_context} (exit code {exc.returncode}){detail}"
        ) from exc


def generate_scanner(lex_file: Path, output_c: Path, verbose: bool) -> None:
    _log(f"Generating C scanner from {lex_file}", verbose)
    _run_tool(
        ["flex", "-o", str(output_c), str(lex_file)],
        error_context="Flex scanner generation failed",
        verbose=verbose,
    )


def build_table_lexer(paths: ProjectPaths, verbose: bool) -> None:
    _log("Ensuring table_lexer is built", verbose)
    _run_tool(
        ["make", "table_lexer"],
        cwd=paths.project_root,
        error_context="Unable to compile table_lexer",
        verbose=verbose,
    )


def extract_flex_tables(
    paths: ProjectPaths, scanner_c: Path, header_out: Path, verbose: bool
) -> None:
    _log(f"Extracting Flex tables into {header_out.name}", verbose)
    with header_out.open("wb") as header_fp:
        header_fp.write(b"#pragma once\n")
        header_fp.flush()
        with scanner_c.open("rb") as scanner_fp:
            _run_tool(
                [str(paths.table_lexer)],
                stdin=scanner_fp,
                stdout=header_fp,
                error_context="Flex table extraction failed",
                verbose=verbose,
            )


def build_transition_engine(
    paths: ProjectPaths, header: Path, temp_dir: Path, verbose: bool
) -> Path:
    _log("Building transition_table engine", verbose)
    _run_tool(
        [
            "make",
            "transition_table",
            f"DFA_HEADER={header}",
            f"TEMP_DIR={temp_dir}",
        ],
        cwd=paths.project_root,
        error_context="Compilation of transition_table engine failed",
        verbose=verbose,
    )
    return temp_dir / "transition_table"


def execute_transition_engine(
    engine_bin: Path,
    symbol_names_path: Path,
    opt_level: int,
    tt_output: Path,
    temp_dir: Path,
    verbose: bool,
) -> str:
    _log(f"Running transition_table (-O{opt_level})", verbose)
    cmd = [
        str(engine_bin),
        str(symbol_names_path),
        f"-O{opt_level}",
        str(tt_output),
    ]
    result = _run_tool(
        cmd,
        cwd=temp_dir,
        stdout=subprocess.PIPE,
        error_context="Transition table generation failed",
        verbose=verbose,
    )
    return result.stdout.decode("utf-8", errors="replace") if isinstance(result.stdout, bytes) else (result.stdout or "")


def run_pipeline(
    config: PipelineConfig, paths: ProjectPaths | None = None
) -> str:
    paths = paths or ProjectPaths.discover()
    input_file = config.input_file.resolve()

    if not input_file.is_file():
        raise DFATTError(f"Input Flex file not found: {config.input_file}")
    if not paths.symbol_names.is_file():
        raise DFATTError(f"Symbol mapping file not found: {paths.symbol_names}")

    with tempfile.TemporaryDirectory(prefix="dfatt-") as tmp_name:
        temp_dir = Path(tmp_name)
        scanner_c = temp_dir / "lex.yy.c"
        flex_header = temp_dir / "flex_table.hpp"
        tt_temp = temp_dir / "tt.txt"

        generate_scanner(input_file, scanner_c, config.verbose)
        build_table_lexer(paths, config.verbose)
        extract_flex_tables(paths, scanner_c, flex_header, config.verbose)
        engine_bin = build_transition_engine(
            paths, flex_header, temp_dir, config.verbose
        )
        formatted_table = execute_transition_engine(
            engine_bin=engine_bin,
            symbol_names_path=paths.symbol_names,
            opt_level=config.opt_level,
            tt_output=tt_temp,
            temp_dir=temp_dir,
            verbose=config.verbose,
        )

        if config.table_output is not None:
            dest = config.table_output
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(tt_temp, dest)
            _log(f"Wrote transition table to {dest}", config.verbose)

        if config.graph_output is not None:
            _log(f"Rendering DFA graph to {config.graph_output}", config.verbose)
            # Lazy import so table-only runs skip matplotlib/networkx startup cost.
            from dfatt.plot import render_dfa

            table = parse_transition_table(tt_temp)
            symbol_names = load_symbol_names(paths.symbol_names)
            render_dfa(table, symbol_names, config.graph_output)

    return formatted_table