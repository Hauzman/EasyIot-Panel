import hashlib
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

from sign_panel_update import HEADER, MAGIC, package


class SignedPanelPackageTest(unittest.TestCase):
    def test_signed_header_binds_version_size_and_image(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            key, public = root / "test.key", root / "test.pem"
            subprocess.run(["openssl", "ecparam", "-name", "prime256v1", "-genkey",
                            "-noout", "-out", str(key)], check=True)
            subprocess.run(["openssl", "ec", "-in", str(key), "-pubout", "-out",
                            str(public)], capture_output=True, check=True)
            image = bytearray(512)
            image[0] = 0xe9
            struct.pack_into("<H", image, 12, 9)
            struct.pack_into("<I", image, 32, 0xabcd5432)
            image[48:56] = b"0.3.4+54"
            image[80:93] = b"easyiot_panel"
            app = root / "app.bin"
            app.write_bytes(image)
            data = package(app, root, key, public).read_bytes()
            header = data[:HEADER.size]
            magic, version, size, digest = HEADER.unpack(header)
            self.assertEqual((magic, version.rstrip(b"\0"), size),
                             (MAGIC, b"0.3.4+54", len(image)))
            start = HEADER.size + 1
            sig_end = start + data[HEADER.size]
            self.assertEqual(data[sig_end:], image)
            self.assertEqual(hashlib.sha256(image).digest(), digest)
            signature = root / "sig"
            signature.write_bytes(data[start:sig_end])
            verify = ["openssl", "dgst", "-sha256", "-verify", str(public),
                      "-signature", str(signature)]
            self.assertEqual(subprocess.run(verify, input=header, capture_output=True).returncode, 0)
            self.assertNotEqual(subprocess.run(verify, input=header[:-1] + bytes([header[-1] ^ 1]),
                                               capture_output=True).returncode, 0)
            self.assertNotEqual(hashlib.sha256(image[:-1]).digest(), digest)
            image[80] = ord("x")
            app.write_bytes(image)
            with self.assertRaises(ValueError):
                package(app, root, key, public)
