from __future__ import annotations

import os
from dataclasses import dataclass
from pathlib import Path


class DFATTError(RuntimeError):
    """Base error for DFATT pipeline failures."""


class ToolExecutionError(DFATTError):
    """Raised when an external build or scanner tool fails."""


@dataclass(frozen=True)
class ProjectPaths:
    project_root: Path
    table_lexer: Path

    @staticmethod
    def _is_project_root(path: Path) -> bool:
        return (path / "Makefile").is_file() and (path / "engine").is_dir()

    @classmethod
    def discover(cls) -> ProjectPaths:
        env_root = os.environ.get("DFATT_ROOT")
        if env_root:
            root = Path(env_root).expanduser().resolve()
            if not cls._is_project_root(root):
                raise DFATTError(
                    f"DFATT_ROOT does not point to a valid DFATT project root: {root}"
                )
            return cls(
                project_root=root,
                table_lexer=root / "build" / "tools" / "table_lexer",
            )

        package_dir = Path(__file__).resolve().parent
        cwd = Path.cwd().resolve()

        # Search upward from the package location, then from the current working directory
        candidates = [package_dir, *package_dir.parents, cwd, *cwd.parents]
        project_root = next((p for p in candidates if cls._is_project_root(p)), None)

        if project_root is None:
            raise DFATTError(
                "Could not locate DFATT project root (expected Makefile and engine/). "
                "Set DFATT_ROOT or run from within the repository."
            )

        return cls(
            project_root=project_root,
            table_lexer=project_root / "build" / "tools" / "table_lexer",
        )
    
@dataclass(frozen=True)
class PipelineConfig:
    input_file: Path
    opt_level: int = 0
    table_output: Path | None = None
    graph_output: Path | None = None
    verbose: bool = False
