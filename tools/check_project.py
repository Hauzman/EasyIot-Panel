#!/usr/bin/env python3
"""Run fast, credential-safe EasyIot-Panel source checks."""

from __future__ import annotations

from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
TEXT_SUFFIXES = {
    ".c", ".cc", ".cpp", ".h", ".hpp", ".cmake", ".md", ".py",
    ".sh", ".txt", ".json", ".yml", ".yaml",
}
CONFLICT_MARKER = re.compile(r"^(<<<<<<<(?: .*)?|=======$|>>>>>>>(?: .*)?)$")
LOG_CALL = re.compile(r"ESP_LOG[A-Z]+\s*\(.*?\);", re.DOTALL)
C_STRING = re.compile(r'"(?:\\.|[^"\\])*"')
SENSITIVE_LOG_IDENTIFIER = re.compile(
    r"\b(password|username|authorization|ssid|host|hostname|hardware_id)\b",
    re.IGNORECASE,
)


class CheckFailure(RuntimeError):
    pass


def git_lines(*args: str) -> list[str]:
    result = subprocess.run(
        ("git", *args), cwd=ROOT, check=True, text=True,
        stdout=subprocess.PIPE,
    )
    return [line for line in result.stdout.splitlines() if line]


def repository_text_files() -> list[Path]:
    raw = subprocess.check_output(
        ("git", "ls-files", "--cached", "--others", "--exclude-standard", "-z"),
        cwd=ROOT,
    )
    paths: list[Path] = []
    for item in raw.split(b"\0"):
        if not item:
            continue
        path = ROOT / item.decode("utf-8", errors="surrogateescape")
        if path.is_file() and (path.suffix.lower() in TEXT_SUFFIXES or
                               path.name in {"CMakeLists.txt", "Makefile"}):
            paths.append(path)
    return paths


def unsafe_firmware_log_calls(text: str) -> list[str]:
    unsafe: list[str] = []
    for call in LOG_CALL.findall(text):
        code_only = C_STRING.sub('""', call)
        if SENSITIVE_LOG_IDENTIFIER.search(code_only):
            unsafe.append(" ".join(call.split()))
    return unsafe


def check_python_syntax() -> None:
    failures: list[str] = []
    for path in sorted((ROOT / "tools").glob("*.py")):
        try:
            compile(path.read_bytes(), str(path), "exec")
        except (OSError, SyntaxError) as error:
            failures.append(f"{path.relative_to(ROOT)}: {error}")
    if failures:
        raise CheckFailure("Python syntax errors:\n" + "\n".join(failures))


def check_conflict_markers() -> None:
    matches: list[str] = []
    for path in repository_text_files():
        try:
            lines = path.read_text(encoding="utf-8").splitlines()
        except UnicodeError:
            continue
        for number, line in enumerate(lines, start=1):
            if CONFLICT_MARKER.fullmatch(line):
                matches.append(f"{path.relative_to(ROOT)}:{number}")
    if matches:
        raise CheckFailure("unresolved conflict markers: " + ", ".join(matches))


def check_local_memory_untracked() -> None:
    tracked = set(git_lines("ls-files"))
    forbidden = sorted(
        path for path in tracked
        if path == "AGENTS.md" or path.startswith(".agent/")
    )
    if forbidden:
        raise CheckFailure("local agent memory is tracked: " + ", ".join(forbidden))


def check_verbose_default_off() -> None:
    kconfig = (ROOT / "components" / "panel_controller" /
               "Kconfig.projbuild").read_text(encoding="utf-8")
    match = re.search(
        r"config EASYIOT_PANEL_VERBOSE_DIAGNOSTICS\n(?P<body>.*?)(?:\nconfig |\nendmenu)",
        kconfig,
        re.DOTALL,
    )
    if not match or not re.search(r"^\s*default n\s*$", match.group("body"), re.MULTILINE):
        raise CheckFailure("verbose diagnostics must remain default-off")


def check_sensitive_firmware_logs() -> None:
    matches: list[str] = []
    for base in (ROOT / "components", ROOT / "main"):
        for path in sorted(base.rglob("*")):
            if path.suffix.lower() not in {".c", ".cc", ".cpp", ".h", ".hpp"}:
                continue
            try:
                calls = unsafe_firmware_log_calls(path.read_text(encoding="utf-8"))
            except UnicodeError:
                continue
            if calls:
                matches.append(f"{path.relative_to(ROOT)}: {calls[0]}")
    if matches:
        raise CheckFailure(
            "firmware log may expose private data:\n" + "\n".join(matches)
        )


def check_whitespace() -> None:
    subprocess.run(("git", "diff", "--check"), cwd=ROOT, check=True)
    subprocess.run(("git", "diff", "--cached", "--check"), cwd=ROOT, check=True)


def run(name: str, operation) -> None:
    operation()
    print(f"[PASS] {name}")


def main() -> int:
    try:
        run("Python syntax", check_python_syntax)
        run("Conflict markers", check_conflict_markers)
        run("Local memory isolation", check_local_memory_untracked)
        run("Verbose diagnostics default", check_verbose_default_off)
        run("Credential-safe firmware logs", check_sensitive_firmware_logs)
        run("Whitespace", check_whitespace)
    except (CheckFailure, OSError, subprocess.SubprocessError) as error:
        print(f"[FAIL] {error}", file=sys.stderr)
        return 1
    print("Project source checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
