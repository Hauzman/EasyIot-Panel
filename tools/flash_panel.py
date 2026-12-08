"""Update an installed EasyIot panel through one guarded esptool connection."""
import argparse
import binascii
import hashlib
import json
from pathlib import Path
import struct
import tempfile
import time

from select_panel_port import is_character_device, is_safe_port_name
from sign_panel_update import SLOT_SIZE

TABLE_OFFSET = 0x8000
TABLE_SIZE = 0xC00
# SHA-256 of the canonical ESP-IDF partition tables (including their MD5 entry).
FACTORY_TABLE = "b9bc6a2cceaf520eff1e7dc55ea37c5e817fd776d8be65bb3c58fb6755ece929"
OTA_TABLE = "08adb5a089a0b8133c2d688271347c822d35b73be471ce247165f3a215c60db6"
SLOTS = (0x10000, 0x420000)
OTADATA = 0x7F0000
SECTOR = 0x1000
USB_READ_SIZE = 512
MAX_READ_ATTEMPTS = 3
MAX_SESSION_RESTARTS = 16
RECORD = struct.Struct("<I20sII")
NEW, PENDING, VALID, INVALID, ABORTED = range(5)


def sequence_crc(sequence):
    return binascii.crc32(struct.pack("<I", sequence), 0xFFFFFFFF)


def next_boot_record(records):
    confirmed = []
    for index, record in enumerate(records):
        if record == b"\xff" * RECORD.size:
            continue
        seq, _, state, crc = RECORD.unpack(record)
        if not 0 < seq < 0xFFFFFFFF or crc != sequence_crc(seq):
            raise ValueError("Invalid OTA boot record. Inspect the panel before flashing.")
        if state in (INVALID, ABORTED):
            continue
        if state != VALID:
            raise ValueError("OTA boot is unconfirmed. Let the panel boot before flashing.")
        confirmed.append((seq, index))
    if not confirmed:
        raise ValueError("No confirmed OTA slot. USB update stopped.")
    if len(confirmed) == 2 and confirmed[0][0] % 2 == confirmed[1][0] % 2:
        raise ValueError("Ambiguous OTA slot history.")
    sequence, record_index = max(confirmed)
    if sequence >= 0xFFFFFFFE:
        raise ValueError("OTA sequence exhausted.")
    new_sequence = sequence + 1
    record = RECORD.pack(new_sequence, b"\xff" * 20, NEW, sequence_crc(new_sequence))
    return (sequence - 1) % 2, 1 - record_index, record


def check_header(header):
    if (len(header) < 112 or header[0] != 0xE9 or not 1 <= header[1] <= 16
            or header[12:14] != b"\x09\x00" or header[23] != 1
            or header[32:36] != bytes.fromhex("3254cdab")
            or header[80:112].split(b"\0", 1)[0] != b"easyiot_panel"):
        raise ValueError("Expected a hashed EasyIot-Panel ESP32-S3 application.")


def check_image(image):
    check_header(image[:112])
    if hashlib.sha256(image[:-32]).digest() != image[-32:]:
        raise ValueError("Application SHA-256 verification failed.")


def read_verified_fallback(read, address):
    # The bootloader can fall through to the other slot if the nominally VALID
    # image is damaged. Check the actual recovery image before touching that slot.
    header = read(address, 112)
    check_header(header)
    end = 24
    for _ in range(header[1]):
        if end + 8 > SLOT_SIZE:
            raise ValueError("Invalid recovery image segment header.")
        _, size = struct.unpack("<II", read(address + end, 8))
        end += 8 + size
    length = (end + 16) // 16 * 16 + 32  # padded XOR checksum, then SHA-256
    if length > SLOT_SIZE:
        raise ValueError("Recovery image exceeds its OTA slot.")
    # Keep one data frame in flight. A large stub read streams ahead of
    # the host, which can stall a USB-UART bridge during a long transfer.
    image = bytearray()
    last_step = 0
    for offset in range(0, length, USB_READ_SIZE):
        size = min(USB_READ_SIZE, length - offset)
        block = read(address + offset, size)
        if len(block) != size:
            raise ValueError(f"Incomplete recovery read at {offset:#x}.")
        image.extend(block)
        step = len(image) * 20 // length
        if step > last_step:
            print(f"Reading recovery app: {len(image) * 100 // length}%", flush=True)
            last_step = step
    check_image(image)
    return image


def flash_application(read, write_verified, app, *, flash_md5=None, previous=None):
    check_image(app)
    table = b"".join(read(TABLE_OFFSET + offset, USB_READ_SIZE)
                     for offset in range(0, TABLE_SIZE, USB_READ_SIZE))
    layout = hashlib.sha256(table).hexdigest()
    if layout == FACTORY_TABLE:
        if len(app) > 0x400000:
            raise ValueError("Application exceeds the factory partition.")
        print("Factory layout. Updating the application at 0x10000.", flush=True)
        write_verified(SLOTS[0], app)
        return
    if layout != OTA_TABLE:
        raise ValueError("Unrecognized partition table. USB update stopped before writing.")
    if len(app) > SLOT_SIZE:
        raise ValueError("Application exceeds an OTA slot.")
    records = [read(OTADATA + i * SECTOR, RECORD.size) for i in range(2)]
    active, next_record, record = next_boot_record(records)
    print(f"Two-slot layout. Verifying recovery app in slot {active} before writing.", flush=True)
    recovery = None
    if flash_md5:
        # A complete device-side digest avoids streaming the installed app
        # through a slow USB bridge when the Mac already has its exact bytes.
        for candidate in (app, previous):
            if candidate is None or len(candidate) > SLOT_SIZE:
                continue
            check_image(candidate)
            if flash_md5(SLOTS[active], len(candidate)) == hashlib.md5(candidate).hexdigest():
                recovery = candidate
                print("Confirmed slot matches the complete local application.", flush=True)
                break
    if recovery is None:
        recovery = read_verified_fallback(read, SLOTS[active])
    if recovery == app:
        print("This application is already installed. Both slots are preserved.")
        return
    print(f"Writing slot {1 - active}. First boot will check the new firmware.", flush=True)
    write_verified(SLOTS[1 - active], app)
    write_verified(OTADATA + next_record * SECTOR, record.ljust(SECTOR, b"\xff"))


def start_stub(rom, baud):
    from esptool.cmds import detect_flash_size
    from esptool.loader import DEFAULT_TIMEOUT

    if rom.CHIP_NAME != "ESP32-S3":
        raise ValueError("Selected USB device is not an ESP32-S3.")
    if (rom.secure_download_mode or rom.get_secure_boot_enabled()
            or rom.get_flash_encryption_enabled()):
        raise ValueError("Unsupported secure flash configuration.")
    loader = rom.run_stub()
    # Use the normal command timeout for subsequent data frames as well.
    loader._port.timeout = DEFAULT_TIMEOUT
    loader.WRITE_FLASH_ATTEMPTS = 1
    if detect_flash_size(loader) != "8MB":
        raise ValueError("Expected an 8 MiB panel.")
    if baud != 115200:
        loader.change_baud(baud)
    return loader


class PanelReader:
    """Resume checked reads only after re-identifying the panel and its boot metadata."""

    def __init__(self, loader, restart, protocol_error):
        self.loader = loader
        self.restart = restart
        self.protocol_error = protocol_error
        self.identity = loader.read_mac()
        self.metadata = {}
        self.restarts = 0

    def flash_md5(self, address, size):
        return self.loader.flash_md5sum(address, size)

    def read(self, address, size):
        for attempt in range(1, MAX_READ_ATTEMPTS + 1):
            try:
                block = self.loader.read_flash(address, size)
                if len(block) != size:
                    raise TimeoutError(f"received {len(block)} of {size} bytes")
            except (self.protocol_error, TimeoutError) as error:
                if attempt == MAX_READ_ATTEMPTS or self.restarts >= MAX_SESSION_RESTARTS:
                    raise ValueError(f"USB read failed at {address:#x}: {error}") from error
                print(f"Retrying USB read at {address:#x} (attempt {attempt + 1}/{MAX_READ_ATTEMPTS}).",
                      flush=True)
                # The stub may still be waiting for an ACK for the damaged
                # frame. Reset into download mode before issuing another read.
                self.restarts += 1
                self.loader = self.restart()
                if self.loader.read_mac() != self.identity:
                    raise ValueError("Panel identity changed during USB readback.")
                for (offset, length), digest in self.metadata.items():
                    if self.flash_md5(offset, length) != digest:
                        raise ValueError("Partition table or boot record changed during USB readback.")
                continue

            if (TABLE_OFFSET <= address < TABLE_OFFSET + TABLE_SIZE
                    or address in (OTADATA, OTADATA + SECTOR)):
                self.metadata[address, size] = hashlib.md5(block).hexdigest()
            return block


def main():
    import esptool

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("--baud", type=int, default=115200)
    args = parser.parse_args()
    if not is_safe_port_name(args.port) or not is_character_device(args.port):
        parser.error("Select a connected panel USB serial port.")
    build = Path(__file__).resolve().parents[1] / "build"
    config = json.loads((build / "config/sdkconfig.json").read_text())
    if config.get("IDF_TARGET") != "esp32s3" or not config.get("BOOTLOADER_APP_ROLLBACK_ENABLE"):
        parser.error("Build the normal rollback-enabled ESP32-S3 firmware first.")
    app = (build / "easyiot_panel.bin").read_bytes()
    check_image(app)
    loader = esptool.detect_chip(args.port, connect_attempts=3)
    try:
        loader = start_stub(loader, args.baud)

        def restart():
            nonlocal loader
            # A stalled bridge can retain partial packets on its open descriptor.
            # Reset and reopen the same selected port, then recheck the panel.
            try:
                loader.hard_reset()
            finally:
                loader._port.close()
            time.sleep(0.5)
            loader = esptool.detect_chip(args.port, connect_attempts=3)
            loader = start_stub(loader, args.baud)
            return loader

        reader = PanelReader(loader, restart, esptool.FatalError)

        def write_verified(address, data):
            with tempfile.NamedTemporaryFile() as temp:
                temp.write(data)
                temp.flush()
                esptool.main(["--chip", "esp32s3", "--port", args.port, "--no-stub",
                              "--after", "no_reset_stub", "write_flash", "--compress",
                              hex(address), temp.name], esp=reader.loader)
            if reader.flash_md5(address, len(data)) != hashlib.md5(data).hexdigest():
                raise ValueError(f"USB write verification failed at {address:#x}.")

        cache = build / "usb-last-verified.bin"
        previous = None
        if cache.is_file() and cache.stat().st_size <= SLOT_SIZE:
            candidate = cache.read_bytes()
            try:
                check_image(candidate)
            except ValueError:
                print("Ignoring an incomplete local recovery copy.", flush=True)
            else:
                previous = candidate

        flash_application(reader.read, write_verified, app, flash_md5=reader.flash_md5,
                          previous=previous)
        # This is an optional cache. The panel's confirmed boot record and
        # its live flash contents are checked afresh on every run.
        try:
            with tempfile.NamedTemporaryFile(dir=build, delete=False) as out:
                out.write(app)
            Path(out.name).replace(cache)
        except OSError:
            print("USB update verified. Local recovery copy could not be saved.")
    finally:
        try:
            if loader._port.is_open:
                loader.hard_reset()
        finally:
            loader._port.close()


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, RuntimeError) as error:
        raise SystemExit(f"Flash stopped: {error}")
