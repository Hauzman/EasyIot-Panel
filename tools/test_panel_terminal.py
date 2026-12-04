import os
from pathlib import Path
import re
import subprocess
import unittest


ROOT = Path(__file__).resolve().parents[1]
BANNER = "ONOFRE  EASYIOT PANEL"


class PanelTerminalTests(unittest.TestCase):
    def test_composite_tasks_schedule_one_header(self):
        env = {**os.environ, "MAKEFLAGS": "", "MFLAGS": ""}
        for goals, expected in (
            (
                ["flash-monitor-panel"],
                ["BUILD", "MEMORY", "EXPORT", "FLASH", "MONITOR"],
            ),
            (["monitor-panel"], ["MONITOR"]),
            (["test", "build"], ["TEST", "BUILD", "MEMORY", "EXPORT"]),
        ):
            with self.subTest(goals=goals):
                result = subprocess.run(
                    ["make", "--no-print-directory", "-n", *goals],
                    cwd=ROOT, env=env, capture_output=True, text=True, check=True,
                )
                self.assertEqual(
                    result.stdout.count("tools/panel_terminal.sh header"), 1
                )
                self.assertEqual(
                    re.findall(
                        r"tools/panel_terminal\.sh (?:stage|device) (\w+)",
                        result.stdout,
                    ),
                    expected,
                )

    def test_status_commands_do_not_repeat_project_banner(self):
        def terminal(*args):
            return subprocess.run(
                ["sh", "tools/panel_terminal.sh", *args],
                cwd=ROOT, capture_output=True, text=True, check=True,
            ).stdout

        self.assertIn(BANNER, terminal("header"))
        build = terminal("stage", "BUILD", "Application image")
        flash = terminal("device", "FLASH", "Test panel", "/dev/cu.usbserial-fixture")
        monitor = terminal("device", "MONITOR", "Test panel", "/dev/cu.usbserial-fixture")
        self.assertIn("BUILD  Application image", build)
        self.assertIn("FLASH  Test panel ESP32-S3", flash)
        self.assertIn("MONITOR  Test panel ESP32-S3", monitor)
        self.assertIn("RP2040      protected", flash)
        self.assertNotIn(BANNER, build + flash + monitor)
