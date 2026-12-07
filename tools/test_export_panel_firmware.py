import tempfile
import unittest
from pathlib import Path

from tools.export_panel_firmware import (
    MARKER,
    embedded_version,
    publish,
    verify,
)


class ExportPanelFirmwareTests(unittest.TestCase):
    def setUp(self) -> None:
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.build = self.root / "build"
        (self.build / "bootloader").mkdir(parents=True)
        (self.build / "partition_table").mkdir()
        self.version = "1.2.3+7"
        app = bytearray(b"A" * 512)
        app[48:48 + 32] = self.version.encode("ascii").ljust(32, b"\0")
        (self.build / "easyiot_panel.bin").write_bytes(app)
        (self.build / "bootloader" / "bootloader.bin").write_bytes(b"B" * 256)
        (self.build / "partition_table" / "partition-table.bin").write_bytes(b"P" * 128)

    def tearDown(self) -> None:
        self.temp.cleanup()

    def test_test_export_and_verify(self) -> None:
        destination = self.root / "release" / "test"
        outputs = publish(root=self.root, build_dir=self.build,
                          destination=destination, channel="test",
                          version=self.version, source_state="modified",
                          build_date="2026-08-26")
        self.assertEqual(len(outputs), 2)
        self.assertTrue((destination / MARKER).is_file())
        info, entries = verify(destination)
        self.assertEqual(info["Version"], self.version)
        self.assertEqual(info["Channel"], "test")
        self.assertEqual(len(entries), 2)
        self.assertGreater(outputs[1].stat().st_size, 0x10000)
        self.assertEqual(embedded_version(outputs[0]), self.version)
        merged = outputs[1].read_bytes()
        self.assertEqual(merged[:256], b"B" * 256)
        self.assertEqual(merged[0x8000:0x8080], b"P" * 128)
        self.assertEqual(merged[0x10000:0x10000 + 512],
                         outputs[0].read_bytes())

    def test_normal_firmware_export_has_no_test_label(self) -> None:
        destination = self.root / "release" / "firmware"
        outputs = publish(root=self.root, build_dir=self.build,
                          destination=destination, channel="firmware",
                          version=self.version, source_state="modified",
                          build_date="2026-08-26")
        self.assertEqual(len(outputs), 1)
        self.assertEqual(outputs[0].name,
                         "ONOFRE_EASYIOT_PANEL_1.2.3+7_2026-08-26.bin")
        info, entries = verify(destination)
        self.assertEqual(info["Channel"], "firmware")
        self.assertIn("overwrites default NVS", info["Full image use"])
        self.assertIn("Flash Panel", info["Preserve settings"])
        self.assertEqual(set(entries), {outputs[0].name})

    def test_candidate_rejects_modified_source(self) -> None:
        with self.assertRaisesRegex(ValueError, "clean Git working tree"):
            publish(root=self.root, build_dir=self.build,
                    destination=self.root / "release" / "candidate",
                    channel="candidate", version=self.version,
                    source_state="modified", build_date="2026-08-26")

    def test_stale_application_identity_is_rejected(self) -> None:
        with self.assertRaisesRegex(ValueError, "stale firmware identity"):
            publish(root=self.root, build_dir=self.build,
                    destination=self.root / "release" / "test",
                    channel="test", version="1.2.3+8",
                    source_state="modified", build_date="2026-08-26")

    def test_checksum_tamper_is_rejected(self) -> None:
        destination = self.root / "release" / "test"
        outputs = publish(root=self.root, build_dir=self.build,
                          destination=destination, channel="test",
                          version=self.version, source_state="modified",
                          build_date="2026-08-26")
        outputs[0].write_bytes(b"tampered")
        with self.assertRaisesRegex(ValueError, "checksum mismatch"):
            verify(destination)

    def test_unowned_destination_is_rejected(self) -> None:
        destination = self.root / "release" / "test"
        destination.mkdir(parents=True)
        (destination / "user-file.txt").write_text("keep", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "unowned directory"):
            publish(root=self.root, build_dir=self.build,
                    destination=destination, channel="test",
                    version=self.version, source_state="modified",
                    build_date="2026-08-26")


if __name__ == "__main__":
    unittest.main()
