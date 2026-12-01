"""Structured findings and the common CLI contract of every script.

Exit codes: 0 = ran, no error-level findings; 1 = ran, error-level findings
present; 2 = bad input (file missing, unparsable, invalid arguments).
"""
from __future__ import annotations

import json
import sys
from dataclasses import asdict, dataclass, field
from typing import Any

SEVERITIES = ("error", "warning", "info")


class InputError(Exception):
    """Input could not be read or understood; maps to exit code 2."""


@dataclass
class Finding:
    check: str
    severity: str
    message: str
    location: str = ""
    data: dict[str, Any] = field(default_factory=dict)

    def __post_init__(self) -> None:
        if self.severity not in SEVERITIES:
            raise ValueError(f"bad severity {self.severity}")


@dataclass
class Report:
    tool: str
    inputs: dict[str, Any]
    metrics: dict[str, Any] = field(default_factory=dict)
    findings: list[Finding] = field(default_factory=list)
    limitations: list[str] = field(default_factory=list)

    def add(self, check: str, severity: str, message: str, location: str = "", **data: Any) -> None:
        self.findings.append(Finding(check, severity, message, location, data))

    def counts(self) -> dict[str, int]:
        return {s: sum(1 for f in self.findings if f.severity == s) for s in SEVERITIES}

    def to_dict(self) -> dict[str, Any]:
        return {
            "tool": self.tool,
            "inputs": self.inputs,
            "summary": self.counts(),
            "metrics": self.metrics,
            "findings": [asdict(f) for f in self.findings],
            "limitations": self.limitations,
        }

    def exit_code(self) -> int:
        return 1 if self.counts()["error"] else 0


def emit(report: Report, out_path: str | None) -> int:
    text = json.dumps(report.to_dict(), indent=2, ensure_ascii=False)
    if out_path:
        with open(out_path, "w", encoding="utf-8") as fh:
            fh.write(text + "\n")
    print(text)
    return report.exit_code()


def run_main(func) -> None:
    """Wrap a script main(): InputError -> exit 2 with a JSON error."""
    try:
        sys.exit(func())
    except InputError as exc:
        print(json.dumps({"error": str(exc)}), file=sys.stderr)
        sys.exit(2)
