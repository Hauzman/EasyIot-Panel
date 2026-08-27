#!/usr/bin/env python3
"""Select a connected panel ESP32-S3 serial port without exposing RP2040."""

from __future__ import annotations

import glob
import os
import re
import stat
import sys
from typing import Callable, Iterable, TextIO


ESP32_PORT_PATTERN = "/dev/cu.usbserial-*"
ESP32_PORT_NAME = re.compile(r"^/dev/cu\.usbserial-[A-Za-z0-9._-]+$")


class PortSelectionError(RuntimeError):
    """Raised when no safe, explicit ESP32-S3 port can be selected."""


def is_safe_port_name(port: str) -> bool:
    return ESP32_PORT_NAME.fullmatch(port) is not None


def is_character_device(port: str) -> bool:
    try:
        return stat.S_ISCHR(os.stat(port).st_mode)
    except OSError:
        return False


def discover_ports(
    globber: Callable[[str], Iterable[str]] = glob.glob,
    device_check: Callable[[str], bool] = is_character_device,
) -> list[str]:
    ports = {
        port for port in globber(ESP32_PORT_PATTERN)
        if is_safe_port_name(port) and device_check(port)
    }
    return sorted(ports)


def choose_port(
    ports: Iterable[str],
    input_fn: Callable[[str], str] = input,
    output: TextIO = sys.stderr,
) -> str:
    choices = sorted(set(ports))
    if not choices:
        raise PortSelectionError(
            "No ESP32-S3 /dev/cu.usbserial-* ports are connected."
        )
    if any(not is_safe_port_name(port) for port in choices):
        raise PortSelectionError("Unsafe serial-port candidate rejected.")
    if len(choices) == 1:
        print(f"Using the only connected ESP32-S3 port: {choices[0]}",
              file=output)
        return choices[0]

    print("Connected USB serial candidates:", file=output)
    for index, port in enumerate(choices, start=1):
        print(f"  {index}. {port}", file=output)
    print("RP2040 /dev/cu.usbmodem* ports are intentionally excluded.",
          file=output)
    print("Select only the SenseCAP panel; do not select an EasyIot board.",
          file=output)

    while True:
        try:
            # Keep stdout reserved for the selected path because the Makefile
            # consumes it through command substitution. Python's built-in
            # input(prompt) writes its prompt to stdout, so render the prompt
            # explicitly on the diagnostic stream and call input with no text.
            print(f"Select panel port [1-{len(choices)}] or q: ",
                  end="", file=output, flush=True)
            answer = input_fn("")
        except EOFError as error:
            raise PortSelectionError(
                "Port selection requires an interactive terminal."
            ) from error
        answer = answer.strip()
        if answer.lower() in {"q", "quit"}:
            raise PortSelectionError("Port selection cancelled.")
        if answer.isdecimal():
            selected = int(answer)
            if 1 <= selected <= len(choices):
                return choices[selected - 1]
        print("Invalid selection; enter one of the displayed numbers.",
              file=output)


def main() -> int:
    try:
        selected = choose_port(discover_ports())
    except PortSelectionError as error:
        print(error, file=sys.stderr)
        return 2
    print(selected)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
