#!/usr/bin/env python3
"""Run fast, credential-safe EasyIot-Panel source checks."""

from __future__ import annotations

import json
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


SAFE_VSCODE_BUTTON_COMMANDS = {
    "make build",
    "make flash-panel",
    "make flash-monitor-panel",
    "make monitor-panel",
}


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


def vscode_workflow_errors(tasks: dict, settings: dict) -> list[str]:
    errors: list[str] = []
    task_items = tasks.get("tasks")
    if not isinstance(task_items, list):
        return ["tasks.json must contain a tasks array"]

    commands: dict[str, str] = {}
    default_builds = 0
    for item in task_items:
        if not isinstance(item, dict):
            errors.append("every VS Code task must be an object")
            continue
        label = item.get("label")
        command = item.get("command")
        if not isinstance(label, str) or not isinstance(command, str):
            errors.append("every VS Code task needs string label and command")
            continue
        if label in commands:
            errors.append(f"duplicate VS Code task label: {label}")
        commands[label] = command
        group = item.get("group")
        if isinstance(group, dict) and group.get("kind") == "build" and \
                group.get("isDefault") is True:
            default_builds += 1
            if command != "make build":
                errors.append("the default Build task must run make build")

    if default_builds != 1:
        errors.append("exactly one default VS Code Build task is required")

    buttons = settings.get("VsCodeTaskButtons.tasks")
    if not isinstance(buttons, list):
        errors.append("workspace task buttons must be configured")
    else:
        for button in buttons:
            task_label = button.get("task") if isinstance(button, dict) else None
            if not isinstance(task_label, str) or task_label not in commands:
                errors.append(f"task button references missing task: {task_label}")
                continue
            if commands[task_label] not in SAFE_VSCODE_BUTTON_COMMANDS:
                errors.append(
                    f"task button uses unapproved command: {commands[task_label]}"
                )

    encoded = json.dumps({"tasks": tasks, "settings": settings}).lower()
    if "usbmodem" in encoded or re.search(
            r"/dev/(?:cu|tty)\.usb(?:serial|modem)", encoded):
        errors.append("VS Code workflow must select ports, never fix a USB path")
    if settings.get("idf.extensionActivationMode") != "never" or \
            settings.get("idf.enableStatusBar") is not False:
        errors.append("conflicting ESP-IDF workspace buttons must remain disabled")
    if settings.get("cmake.configureOnOpen") is not False or \
            settings.get("cmake.automaticReconfigure") is not False:
        errors.append("automatic desktop CMake configuration must remain disabled")
    if settings.get("cmake.options.statusBarVisibility") != "hidden":
        errors.append("CMake Run/Debug status controls must remain hidden")
    return errors


def check_vscode_workflow() -> None:
    vscode = ROOT / ".vscode"
    try:
        tasks = json.loads((vscode / "tasks.json").read_text(encoding="utf-8"))
        settings = json.loads(
            (vscode / "settings.json").read_text(encoding="utf-8")
        )
        extensions = json.loads(
            (vscode / "extensions.json").read_text(encoding="utf-8")
        )
    except (OSError, json.JSONDecodeError) as error:
        raise CheckFailure(f"invalid VS Code workspace JSON: {error}") from error

    errors = vscode_workflow_errors(tasks, settings)
    if "spencerwmiles.vscode-task-buttons" not in \
            extensions.get("recommendations", []):
        errors.append("the safe task-button extension must remain recommended")
    if "espressif.esp-idf-extension" not in \
            extensions.get("unwantedRecommendations", []):
        errors.append("the conflicting ESP-IDF extension must remain unwanted here")
    if errors:
        raise CheckFailure("unsafe VS Code workflow:\n" + "\n".join(errors))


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
        run("Safe VS Code workflow", check_vscode_workflow)
        run("Whitespace", check_whitespace)
    except (CheckFailure, OSError, subprocess.SubprocessError) as error:
        print(f"[FAIL] {error}", file=sys.stderr)
        return 1
    print("Project source checks passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
