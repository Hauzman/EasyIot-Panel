#!/usr/bin/env python3
"""Create and verify local EasyIot-Panel firmware exports."""

from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from datetime import date


MARKER = ".easyiot-panel-export"
FLASH_SIZE = 8 * 1024 * 1024
APP_OFFSET = 0x10000
PARTITION_OFFSET = 0x8000
VERSION_OFFSET = 48
VERSION_LENGTH = 32


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def embedded_version(app_image: Path) -> str:
    with app_image.open("rb") as source:
        source.seek(VERSION_OFFSET)
        raw = source.read(VERSION_LENGTH)
    return raw.split(b"\0", 1)[0].decode("ascii", errors="strict")


def merge_flash_image(bootloader: Path, partition: Path, app: Path,
                      output: Path) -> None:
    regions = ((0, bootloader), (PARTITION_OFFSET, partition), (APP_OFFSET, app))
    previous_end = 0
    end = 0
    blobs: list[tuple[int, bytes]] = []
    for offset, path in regions:
        data = path.read_bytes()
        if not data:
            raise ValueError(f"empty firmware input: {path}")
        if offset < previous_end:
            raise ValueError(f"firmware regions overlap at 0x{offset:X}")
        previous_end = offset + len(data)
        end = max(end, previous_end)
        blobs.append((offset, data))
    if end > FLASH_SIZE:
        raise ValueError("merged firmware exceeds the 8 MB flash capacity")
    merged = bytearray(b"\xff" * end)
    for offset, data in blobs:
        merged[offset:offset + len(data)] = data
    output.write_bytes(merged)


def validate_destination(destination: Path) -> None:
    if destination.exists() and not (destination / MARKER).is_file():
        raise ValueError(f"refusing to replace unowned directory: {destination}")


def publish(*, root: Path, build_dir: Path, destination: Path, channel: str,
            version: str, source_state: str, build_date: str) -> list[Path]:
    if channel not in {"firmware", "test", "candidate"}:
        raise ValueError("channel must be firmware, test, or candidate")
    if channel == "candidate" and source_state != "clean":
        raise ValueError("candidate export requires a clean Git working tree")
    if len(build_date) != 10 or build_date[4] != "-" or build_date[7] != "-":
        raise ValueError("build date must use YYYY-MM-DD")

    app = build_dir / "easyiot_panel.bin"
    bootloader = build_dir / "bootloader" / "bootloader.bin"
    partition = build_dir / "partition_table" / "partition-table.bin"
    for source in (app, bootloader, partition):
        if not source.is_file():
            raise FileNotFoundError(f"missing firmware input: {source}")
    actual_version = embedded_version(app)
    if actual_version != version:
        raise ValueError(
            f"stale firmware identity: binary={actual_version or 'unknown'} "
            f"source={version}"
        )

    root = root.resolve()
    build_dir = build_dir.resolve()
    destination = destination.resolve()
    if destination == build_dir or build_dir in destination.parents:
        raise ValueError("export directory must be separate from build directory")
    validate_destination(destination)
    destination.parent.mkdir(parents=True, exist_ok=True)

    if channel == "firmware":
        token = f"ONOFRE_EASYIOT_PANEL_{version}_{build_date}"
        app_name = None
        full_name = f"{token}.bin"
    else:
        token = f"EasyIot_Panel_{channel.upper()}_v{version}_{build_date}"
        app_name = f"{token}_app.bin"
        full_name = f"{token}_full.bin"
    staging = Path(tempfile.mkdtemp(prefix=f".{destination.name}.new-",
                                    dir=destination.parent))
    backup = destination.parent / f".{destination.name}.old"
    try:
        full_output = staging / full_name
        merge_flash_image(bootloader, partition, app, full_output)
        outputs = [full_output]
        app_output = None
        if app_name is not None:
            app_output = staging / app_name
            shutil.copy2(app, app_output)
            outputs.insert(0, app_output)
        sums = "".join(f"{sha256(path)}  {path.name}\n" for path in outputs)
        (staging / "SHA256SUMS.txt").write_text(sums, encoding="ascii")
        image_lines = []
        if app_output is not None:
            image_lines.append(f"Application image: {app_output.name}")
        image_lines.append(f"Full flash image: {full_output.name}")
        sdkconfig = root / "sdkconfig"
        verbose_diagnostics = sdkconfig.is_file() and any(
            line.strip() == "CONFIG_EASYIOT_PANEL_VERBOSE_DIAGNOSTICS=y"
            for line in sdkconfig.read_text(encoding="utf-8").splitlines()
        )
        (staging / "BUILD_INFO.txt").write_text(
            "\n".join((
                "EASYIOT PANEL FIRMWARE EXPORT",
                "",
                f"Version: {version}",
                f"Channel: {channel}",
                f"Source: {source_state}",
                f"Build date: {build_date}",
                "Target: ESP32-S3 / SenseCAP Indicator D1S, D1L, or D1Pro",
                f"Application offset: 0x{APP_OFFSET:X}",
                "Full image offset: 0x0",
                "Full image use: Fresh installation. Writing it overwrites default NVS.",
                "Preserve settings: Use the Flash Panel or Flash + Monitor task.",
                "RP2040 firmware: unchanged and not included",
                "Verbose diagnostics: " +
                ("enabled (redacted)" if verbose_diagnostics else "disabled"),
                "",
                *image_lines,
                "",
            )), encoding="ascii")
        (staging / MARKER).write_text(
            "Owned by tools/export_panel_firmware.py\n", encoding="ascii")

        if backup.exists():
            shutil.rmtree(backup)
        if destination.exists():
            os.replace(destination, backup)
        try:
            os.replace(staging, destination)
        except Exception:
            if backup.exists() and not destination.exists():
                os.replace(backup, destination)
            raise
        if backup.exists():
            shutil.rmtree(backup)
    finally:
        if staging.exists():
            shutil.rmtree(staging)

    return [destination / path.name for path in outputs]


def verify(destination: Path) -> tuple[dict[str, str], dict[str, str]]:
    destination = destination.resolve()
    if not destination.is_dir() or not (destination / MARKER).is_file():
        raise ValueError(f"not an owned EasyIot-Panel export: {destination}")
    info_path = destination / "BUILD_INFO.txt"
    sums_path = destination / "SHA256SUMS.txt"
    if not info_path.is_file() or not sums_path.is_file():
        raise ValueError("export metadata is incomplete")
    info: dict[str, str] = {}
    for line in info_path.read_text(encoding="ascii").splitlines():
        if ": " in line:
            key, value = line.split(": ", 1)
            info[key] = value
    required = {"Version", "Channel", "Source", "Build date",
                "Full flash image"}
    if info.get("Channel") != "firmware":
        required.add("Application image")
    if not required.issubset(info):
        raise ValueError("export build information is incomplete")
    expected_names = {info["Full flash image"]}
    if "Application image" in info:
        expected_names.add(info["Application image"])
    entries: dict[str, str] = {}
    for line in sums_path.read_text(encoding="ascii").splitlines():
        digest, separator, name = line.partition("  ")
        if not separator or len(digest) != 64 or name in entries:
            raise ValueError("invalid checksum manifest")
        entries[name] = digest
    if set(entries) != expected_names:
        raise ValueError("checksum filenames do not match build information")
    for name, expected in entries.items():
        path = destination / name
        if not path.is_file() or sha256(path) != expected:
            raise ValueError(f"firmware checksum mismatch: {name}")
    return info, entries


def git_output(root: Path, *args: str) -> str:
    return subprocess.check_output(
        ("git", *args), cwd=root, text=True, stderr=subprocess.DEVNULL
    ).strip()


def project_identity(root: Path) -> tuple[str, str]:
    base = (root / "version.txt").read_text(encoding="ascii").strip()
    count = git_output(root, "rev-list", "--count", "HEAD")
    state = "clean" if not git_output(root, "status", "--porcelain=v1") else "modified"
    return f"{base}+{count}", state


def print_verified(destination: Path, info: dict[str, str],
                   entries: dict[str, str]) -> None:
    print("EasyIot-Panel firmware export verified:")
    print(f"  Version: {info['Version']}")
    print(f"  Channel: {info['Channel']}")
    print(f"  Source: {info['Source']}")
    print(f"  Build date: {info['Build date']}")
    for label in ("Application image", "Full flash image"):
        if label not in info:
            continue
        name = info[label]
        print(f"  {label}: {destination.resolve() / name}")
        print(f"    SHA-256: {entries[name]}")
    print("  RP2040 firmware: unchanged and not included")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("command", choices=("publish", "verify"))
    parser.add_argument("--channel", required=True,
                        choices=("firmware", "test", "candidate"))
    parser.add_argument("--root", type=Path, default=Path.cwd())
    parser.add_argument("--build-dir", type=Path, default=Path("build"))
    parser.add_argument("--out-dir", type=Path)
    args = parser.parse_args()
    root = args.root.resolve()
    destination = (args.out_dir or root / "release" / args.channel).resolve()
    try:
        if args.command == "publish":
            version, state = project_identity(root)
            publish(root=root, build_dir=(root / args.build_dir),
                    destination=destination, channel=args.channel,
                    version=version, source_state=state,
                    build_date=date.today().isoformat())
        info, entries = verify(destination)
        if info["Channel"] != args.channel:
            raise ValueError("export channel does not match requested channel")
        print_verified(destination, info, entries)
    except (OSError, UnicodeError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit(f"Firmware export failed: {error}") from error


if __name__ == "__main__":
    main()
