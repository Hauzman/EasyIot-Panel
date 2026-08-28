#!/usr/bin/env python3
"""Fail the firmware build when static memory loses its safety margin."""

from __future__ import annotations

import json
import re
import subprocess
import sys
from pathlib import Path


MIN_DIRAM_REMAIN = 160 * 1024
MIN_EXTERNAL_BSS = 48 * 1024


def external_bss_size(map_text: str) -> int:
    match = re.search(
        r"^\.ext_ram\.bss\s+0x[0-9a-fA-F]+\s+0x([0-9a-fA-F]+)\s*$",
        map_text,
        re.MULTILINE,
    )
    if not match:
        raise ValueError(".ext_ram.bss section was not found in the linker map")
    return int(match.group(1), 16)


def validate(summary: dict[str, object], ext_bss: int) -> list[str]:
    errors: list[str] = []
    remaining = int(summary.get("diram_remain", 0))
    if remaining < MIN_DIRAM_REMAIN:
        errors.append(
            f"shared static D/IRAM margin is {remaining} bytes; "
            f"minimum is {MIN_DIRAM_REMAIN}"
        )
    if ext_bss < MIN_EXTERNAL_BSS:
        errors.append(
            f"external BSS is {ext_bss} bytes; expected at least "
            f"{MIN_EXTERNAL_BSS} bytes of PSRAM-safe state"
        )
    return errors


def load_size_summary(map_path: Path) -> dict[str, object]:
    completed = subprocess.run(
        [sys.executable, "-m", "esp_idf_size", "--format", "json", str(map_path)],
        check=True,
        capture_output=True,
        text=True,
    )
    return json.loads(completed.stdout)


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: check_memory_budget.py <firmware.map>", file=sys.stderr)
        return 2
    map_path = Path(sys.argv[1])
    if not map_path.is_file():
        print(f"memory check: linker map not found: {map_path}", file=sys.stderr)
        return 2
    try:
        summary = load_size_summary(map_path)
        ext_bss = external_bss_size(map_path.read_text(errors="replace"))
    except (OSError, ValueError, subprocess.CalledProcessError, json.JSONDecodeError) as error:
        print(f"memory check: unable to inspect linker map: {error}", file=sys.stderr)
        return 2
    errors = validate(summary, ext_bss)
    if errors:
        for error in errors:
            print(f"memory check: {error}", file=sys.stderr)
        return 1
    remaining = int(summary["diram_remain"])
    print(
        f"Memory budget: {remaining} bytes shared D/IRAM free; "
        f"{ext_bss} bytes zero-initialized state in PSRAM"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
