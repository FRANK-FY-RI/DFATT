from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path


class DFATTError(RuntimeError):
    """Base error for DFATT pipeline failures."""


class ToolExecutionError(DFATTError):
    """Raised when an external build or scanner tool fails."""


@dataclass(frozen=True)
class ProjectPaths:
    package_dir: Path
    orchestration_dir: Path
    project_root: Path
    table_lexer: Path
    default_graph: Path

    @classmethod
    def discover(cls) -> ProjectPaths:
        package_dir = Path(__file__).resolve().parent

        # Search upward from the package location, then from the current working directory
        candidates = [package_dir, *package_dir.parents, Path.cwd(), *Path.cwd().parents]
        project_root = next(
            (p for p in candidates if (p / "Makefile").is_file() and (p / "engine").is_dir()),
            package_dir.parent.parent,
        )

        orchestration_dir = project_root / "orchestration"
        return cls(
            package_dir=package_dir,
            orchestration_dir=orchestration_dir,
            project_root=project_root,
            table_lexer=project_root / "build" / "tools" / "table_lexer",
            default_graph=project_root / "build" / "graph.png",
        )
    
@dataclass(frozen=True)
class PipelineConfig:
    input_file: Path
    opt_level: int = 0
    table_output: Path | None = None
    graph_output: Path | None = None
    verbose: bool = False
