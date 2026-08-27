#!/usr/bin/env python3
"""Guard a panel serial port and release only this project's own monitor."""

from __future__ import annotations

import argparse
import os
from pathlib import Path
import signal
import subprocess
import sys
import time
from collections.abc import Callable, Iterable

from select_panel_port import is_safe_port_name


class PortBusyError(RuntimeError):
    """Raised when a serial port cannot be prepared safely."""


def is_owned_panel_monitor(
    command: str,
    port: str,
    project_root: Path,
) -> bool:
    expected_elf = str(project_root / "build" / "easyiot_panel.elf")
    monitor_marker = (
        "-m esp_idf_monitor" in command
        or "idf_monitor.py" in command
    )
    return monitor_marker and port in command and expected_elf in command


def find_port_holders(port: str) -> list[int]:
    try:
        result = subprocess.run(
            ["lsof", "-t", "--", port],
            check=False,
            capture_output=True,
            text=True,
        )
    except OSError as error:
        raise PortBusyError(
            "Cannot inspect the panel port because lsof is unavailable."
        ) from error
    if result.returncode not in (0, 1):
        raise PortBusyError("Could not inspect the selected panel port.")

    holders: set[int] = set()
    for line in result.stdout.splitlines():
        value = line.strip()
        if value.isdecimal():
            holders.add(int(value))
    return sorted(holders)


def read_process_command(pid: int) -> str:
    try:
        result = subprocess.run(
            ["ps", "-p", str(pid), "-o", "command="],
            check=False,
            capture_output=True,
            text=True,
        )
    except OSError:
        return ""
    return result.stdout.strip() if result.returncode == 0 else ""


def terminate_process(pid: int) -> None:
    os.kill(pid, signal.SIGTERM)


def prepare_panel_port(
    port: str,
    release_owned_monitor: bool,
    project_root: Path,
    *,
    holders_fn: Callable[[str], list[int]] = find_port_holders,
    command_fn: Callable[[int], str] = read_process_command,
    terminate_fn: Callable[[int], None] = terminate_process,
    sleep_fn: Callable[[float], None] = time.sleep,
    wait_attempts: int = 30,
) -> list[int]:
    if not is_safe_port_name(port):
        raise PortBusyError("Unsafe panel serial-port path rejected.")

    holders = holders_fn(port)
    if not holders:
        return []

    owned = [
        pid for pid in holders
        if is_owned_panel_monitor(command_fn(pid), port, project_root)
    ]
    foreign = [pid for pid in holders if pid not in owned]
    if foreign:
        joined = ", ".join(str(pid) for pid in foreign)
        raise PortBusyError(
            f"Panel port is busy (PID {joined}). Stop that serial application "
            "before flashing."
        )
    if not release_owned_monitor:
        joined = ", ".join(str(pid) for pid in owned)
        raise PortBusyError(
            f"EasyIot-Panel monitor is already using this port (PID {joined}). "
            "Use its terminal, or stop it with Ctrl+]."
        )

    for pid in owned:
        print(
            f"Stopping previous EasyIot-Panel monitor (PID {pid})...",
            file=sys.stderr,
        )
        try:
            terminate_fn(pid)
        except ProcessLookupError:
            pass
        except OSError as error:
            raise PortBusyError(
                f"Could not stop the previous panel monitor (PID {pid})."
            ) from error

    for _ in range(wait_attempts):
        remaining = holders_fn(port)
        if not remaining:
            print("Panel serial port released.", file=sys.stderr)
            return owned
        sleep_fn(0.1)

    joined = ", ".join(str(pid) for pid in holders_fn(port))
    raise PortBusyError(
        f"Panel port is still busy (PID {joined}). Stop the old monitor "
        "manually; it was not force-killed."
    )


def parse_args(arguments: Iterable[str] | None = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("port")
    parser.add_argument(
        "--release-owned-monitor",
        action="store_true",
        help="stop only this project's own ESP-IDF monitor before flashing",
    )
    return parser.parse_args(arguments)


def main(arguments: Iterable[str] | None = None) -> int:
    args = parse_args(arguments)
    project_root = Path(__file__).resolve().parent.parent
    try:
        prepare_panel_port(
            args.port,
            args.release_owned_monitor,
            project_root,
        )
    except PortBusyError as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
