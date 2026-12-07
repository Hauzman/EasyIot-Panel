import hashlib
import struct
import unittest
from unittest.mock import Mock

import flash_panel as flash


def table(factory):
    entries = [
        (1, 2, 0x9000, 0x6000, b"nvs"),
        (1, 1, 0xF000, 0x1000, b"phy_init"),
        (0, 0, 0x10000, 0x400000, b"factory") if factory
        else (0, 16, 0x10000, 0x3D0000, b"ota_0"),
        (1, 2, 0x410000, 0x10000, b"paneldash"),
    ]
    if not factory:
        entries.extend([(0, 17, 0x420000, 0x3D0000, b"ota_1"),
                        (1, 0, 0x7F0000, 0x2000, b"otadata")])
    data = b"".join(struct.pack("<HBBII16sI", 0x50AA, *entry, 0) for entry in entries)
    trailer = b"\xeb\xeb" + b"\xff" * 14 + hashlib.md5(data).digest()
    return (data + trailer).ljust(flash.TABLE_SIZE, b"\xff")


def image(version):
    data = bytearray(144)
    data[:2] = b"\xe9\x01"
    data[12] = 9
    data[23] = 1
    struct.pack_into("<II", data, 24, 0x3C000020, 96)
    data[32:36] = bytes.fromhex("3254cdab")
    data[48:48 + len(version)] = version
    data[80:93] = b"easyiot_panel"
    return bytes(data) + hashlib.sha256(data).digest()


def record(seq, state):
    return flash.RECORD.pack(seq, b"\xff" * 20, state, flash.sequence_crc(seq))


class FlashTests(unittest.TestCase):
    def setUp(self):
        self.memory = bytearray(b"\xff") * 0x800000
        self.writes = []
        self.new = image(b"0.3.5+57")
        self.old = image(b"0.3.5+56")

    def put(self, address, data):
        self.memory[address:address + len(data)] = data

    def read(self, address, length):
        return bytes(self.memory[address:address + length])

    def write(self, address, data):
        self.writes.append(address)
        self.put(address, data)

    def install(self):
        flash.flash_application(self.read, self.write, self.new)

    def setup_ota(self, seq, index):
        self.put(0x8000, table(False))
        self.put(flash.OTADATA + index * flash.SECTOR, record(seq, flash.VALID))
        self.put(flash.SLOTS[(seq - 1) % 2], self.old)

    def test_factory_updates_only_app(self):
        self.put(0x8000, table(True))
        self.install()
        self.assertEqual(self.writes, [0x10000])

    def test_ota_both_slots_and_independent_metadata_order(self):
        for seq, index in [(7, 0), (8, 0), (7, 1), (8, 1)]:
            with self.subTest(seq=seq, index=index):
                self.setup_ota(seq, index)
                sector = flash.OTADATA + (1 - index) * flash.SECTOR
                self.put(sector, record(seq - 1, flash.VALID))
                before = self.memory.copy()
                self.writes.clear()
                self.install()
                slot = flash.SLOTS[seq % 2]
                before[slot:slot + len(self.new)] = self.new
                before[sector:sector + flash.SECTOR] = record(seq + 1, flash.NEW).ljust(flash.SECTOR, b"\xff")
                self.assertEqual(self.writes, [slot, sector])
                self.assertEqual(before, self.memory)

    def test_reuses_aborted_slot(self):
        self.setup_ota(5, 0)
        self.put(flash.OTADATA + flash.SECTOR, record(6, flash.ABORTED))
        self.install()
        self.assertEqual(self.writes, [flash.SLOTS[1], flash.OTADATA + flash.SECTOR])

    def test_identical_image_keeps_older_slot(self):
        self.setup_ota(8, 1)
        self.new = self.old
        self.install()
        self.assertFalse(self.writes)

    def test_multi_sector_recovery_and_usb_stall_before_write(self):
        self.setup_ota(1, 0)
        body = bytearray(self.old[:-32]) + bytes(3 * flash.SECTOR)
        struct.pack_into("<I", body, 28, 96 + 3 * flash.SECTOR)
        fallback = body + hashlib.sha256(body).digest()
        self.put(flash.SLOTS[0], fallback)

        def usb_read(address, size):
            self.assertLessEqual(size, flash.USB_READ_SIZE)
            if address == flash.SLOTS[0] + flash.SECTOR:
                raise TimeoutError("USB receive timeout")
            return self.read(address, size)

        with self.assertRaises(TimeoutError):
            flash.flash_application(usb_read, self.write, self.new)
        self.assertFalse(self.writes)
        self.assertEqual(flash.read_verified_fallback(self.read, flash.SLOTS[0]), fallback)

    def test_retries_partial_read_without_losing_confirmed_bytes(self):
        self.setup_ota(1, 0)
        first, second = Mock(), Mock()
        first.read_mac.return_value = second.read_mac.return_value = (1, 2, 3, 4, 5, 6)
        attempts = []

        def short_read(address, size):
            if address == flash.SLOTS[0] and size == len(self.old):
                attempts.append((address, size))
                return b"x" * (size - 1)
            return self.read(address, size)

        first.read_flash.side_effect = short_read
        second.read_flash.side_effect = self.read
        second.flash_md5sum.side_effect = lambda a, n: hashlib.md5(self.read(a, n)).hexdigest()
        restart = Mock(return_value=second)
        reader = flash.PanelReader(first, restart, RuntimeError)
        flash.flash_application(reader.read, self.write, self.new)
        restart.assert_called_once_with(first._port)
        self.assertEqual(second.read_flash.call_args_list[0].args, attempts[0])
        self.assertEqual(self.writes, [flash.SLOTS[1], flash.OTADATA + flash.SECTOR])

    def test_usb_disconnect_or_exhausted_retries_stop_before_write(self):
        self.setup_ota(1, 0)
        for error, retries in [(RuntimeError("short frame"), 2),
                               (TimeoutError("timeout"), 2), (OSError("unplugged"), 0)]:
            with self.subTest(error=error):
                loader = Mock()
                loader.read_flash.side_effect = error
                restart = Mock(return_value=loader)
                reader = flash.PanelReader(loader, restart, RuntimeError)
                with self.assertRaises((ValueError, OSError)):
                    flash.flash_application(reader.read, self.write, self.new)
                self.assertEqual(restart.call_count, retries)
                self.assertFalse(self.writes)

    def test_restarts_are_also_bounded_across_different_blocks(self):
        loader = Mock()
        loader.read_flash.side_effect = [TimeoutError(), b"x"] * flash.MAX_SESSION_RESTARTS + [TimeoutError()]
        restart = Mock(return_value=loader)
        reader = flash.PanelReader(loader, restart, RuntimeError)
        for offset in range(flash.MAX_SESSION_RESTARTS):
            self.assertEqual(reader.read(flash.SLOTS[0] + offset, 1), b"x")
        with self.assertRaisesRegex(ValueError, "USB read failed"):
            reader.read(flash.SLOTS[0] + flash.MAX_SESSION_RESTARTS, 1)
        self.assertEqual(restart.call_count, flash.MAX_SESSION_RESTARTS)

    def test_changed_device_or_metadata_aborts_recovery(self):
        for other_identity in (True, False):
            with self.subTest(other_identity=other_identity):
                first, second = Mock(), Mock()
                first.read_mac.return_value = b"panel1"
                second.read_mac.return_value = b"panel2" if other_identity else b"panel1"
                first.read_flash.side_effect = [bytes(32), TimeoutError()]
                second.flash_md5sum.return_value = "different"
                reader = flash.PanelReader(first, Mock(return_value=second), RuntimeError)
                reader.read(flash.OTADATA, 32)
                with self.assertRaisesRegex(ValueError, "changed"):
                    reader.read(flash.SLOTS[1], 32)
                second.read_flash.assert_not_called()

    def test_device_digest_matches_exact_previous_build_before_write(self):
        self.setup_ota(1, 0)
        def metadata_read(address, size):
            self.assertFalse(flash.SLOTS[0] <= address < flash.SLOTS[0] + flash.SLOT_SIZE)
            return self.read(address, size)
        def flash_md5(address, size):
            return hashlib.md5(self.read(address, size)).hexdigest()
        flash.flash_application(metadata_read, self.write, self.new,
                                flash_md5=flash_md5, previous=self.old)
        self.assertEqual(self.writes, [flash.SLOTS[1], flash.OTADATA + flash.SECTOR])

    def test_unmatched_cache_still_checks_fallback(self):
        self.setup_ota(1, 0)
        self.memory[flash.SLOTS[0] + 112] ^= 1
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            flash.flash_application(self.read, self.write, self.new,
                                    flash_md5=lambda address, size: "mismatch",
                                    previous=self.old)
        self.assertFalse(self.writes)

    def test_failed_image_verification_never_selects_slot(self):
        self.setup_ota(7, 0)
        def interrupted(address, data):
            self.write(address, data[:32])
            raise OSError("USB disconnected")
        with self.assertRaises(OSError):
            flash.flash_application(self.read, interrupted, self.new)
        self.assertEqual(self.writes, [flash.SLOTS[1]])
        self.install()
        self.assertEqual(self.writes[-1], flash.OTADATA + flash.SECTOR)

    def test_rejects_unknown_layout_or_corrupt_fallback(self):
        with self.assertRaisesRegex(ValueError, "partition table"):
            self.install()
        self.setup_ota(1, 0)
        self.memory[flash.SLOTS[0] + 112] ^= 1
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            self.install()
        self.assertFalse(self.writes)

    def test_refuses_unconfirmed_damaged_or_ambiguous_metadata(self):
        self.setup_ota(3, 0)
        for other in (record(4, flash.NEW), record(4, flash.PENDING),
                      record(4, 99), record(4, flash.VALID)[:-1] + b"!",
                      record(3, flash.VALID), record(0xFFFFFFFE, flash.VALID)):
            self.put(flash.OTADATA + flash.SECTOR, other)
            with self.assertRaises(ValueError):
                self.install()
        self.assertFalse(self.writes)
