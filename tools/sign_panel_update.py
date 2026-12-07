#!/usr/bin/env python3
"""Package a two-slot panel application with a publisher-signed header."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile

MAGIC = b"EasyIot-S3-OTA1\0"
HEADER = struct.Struct("<16s32sI32s")
SLOT_SIZE = 0x3D0000


def package(app, output_dir, key, public_key):
    image = app.read_bytes()
    if not 256 <= len(image) <= SLOT_SIZE or image[0] != 0xE9:
        raise ValueError("Expected an ESP application fitting a panel OTA slot")
    if image[12:14] != b"\x09\x00" or image[32:36] != bytes.fromhex("3254cdab"):
        raise ValueError("Expected an ESP32-S3 application descriptor")
    if image[80:112].split(b"\0")[0] != b"easyiot_panel":
        raise ValueError("Wrong firmware project")
    version = image[48:80].split(b"\0")[0]
    if not re.fullmatch(rb"[0-9]+\.[0-9]+\.[0-9]+\+[0-9]+", version) or len(version) >= 32:
        raise ValueError("Invalid embedded panel version")
    header = HEADER.pack(MAGIC, version, len(image), hashlib.sha256(image).digest())
    signature = subprocess.run(["openssl", "dgst", "-sha256", "-sign", str(key)],
                               input=header, capture_output=True, check=True).stdout
    if not 1 <= len(signature) <= 72:
        raise ValueError("Expected a P-256 signature")
    with tempfile.NamedTemporaryFile() as sig:
        sig.write(signature)
        sig.flush()
        subprocess.run(["openssl", "dgst", "-sha256", "-verify", str(public_key),
                        "-signature", sig.name], input=header, check=True, capture_output=True)
    output_dir.mkdir(parents=True, exist_ok=True)
    path = output_dir / ("EasyIot-Panel_" + version.decode("ascii") + ".ota")
    with tempfile.NamedTemporaryFile(dir=output_dir, delete=False) as tmp:
        tmp.write(header + bytes([len(signature)]) + signature + image)
    Path(tmp.name).replace(path)
    return path


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("output_dir", type=Path)
    parser.add_argument("--key", required=True, type=Path)
    args = parser.parse_args()
    public = Path(__file__).resolve().parents[1] / "components/panel_updates/ota_public.pem"
    config = json.loads((args.app.parent / "config/sdkconfig.json").read_text())
    if not config.get("BOOTLOADER_APP_ROLLBACK_ENABLE") or config.get("IDF_TARGET") != "esp32s3":
        parser.error("Expected an ESP32-S3 build with first-boot rollback enabled")
    if public.read_bytes() not in args.app.read_bytes():
        parser.error("Expected the panel release public key in the application")
    print(package(args.app, args.output_dir, args.key, public))
