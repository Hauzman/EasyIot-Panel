from contextlib import redirect_stderr
import io
from pathlib import Path
import unittest

from panel_port_guard import (
    PortBusyError,
    is_owned_panel_monitor,
    prepare_panel_port,
)


PROJECT_ROOT = Path("/workspace/EasyIot-Panel")
PORT = "/dev/cu.usbserial-1110"
MONITOR_COMMAND = (
    "/python -m esp_idf_monitor -p /dev/cu.usbserial-1110 "
    "/workspace/EasyIot-Panel/build/easyiot_panel.elf --no-reset"
)


class PanelPortGuardTests(unittest.TestCase):
    def test_recognizes_only_exact_project_monitor(self) -> None:
        self.assertTrue(
            is_owned_panel_monitor(MONITOR_COMMAND, PORT, PROJECT_ROOT)
        )
        self.assertFalse(
            is_owned_panel_monitor(
                MONITOR_COMMAND.replace("easyiot_panel.elf", "other.elf"),
                PORT,
                PROJECT_ROOT,
            )
        )
        self.assertFalse(
            is_owned_panel_monitor(
                MONITOR_COMMAND.replace(PORT, "/dev/cu.usbserial-220"),
                PORT,
                PROJECT_ROOT,
            )
        )

    def test_free_port_needs_no_action(self) -> None:
        terminated: list[int] = []
        result = prepare_panel_port(
            PORT,
            True,
            PROJECT_ROOT,
            holders_fn=lambda _: [],
            terminate_fn=terminated.append,
        )
        self.assertEqual(result, [])
        self.assertEqual(terminated, [])

    def test_releases_owned_monitor(self) -> None:
        calls = iter([[42], []])
        terminated: list[int] = []
        with redirect_stderr(io.StringIO()):
            result = prepare_panel_port(
                PORT,
                True,
                PROJECT_ROOT,
                holders_fn=lambda _: next(calls),
                command_fn=lambda _: MONITOR_COMMAND,
                terminate_fn=terminated.append,
                sleep_fn=lambda _: None,
            )
        self.assertEqual(result, [42])
        self.assertEqual(terminated, [42])

    def test_monitor_mode_does_not_replace_running_monitor(self) -> None:
        with self.assertRaisesRegex(PortBusyError, "already using"):
            prepare_panel_port(
                PORT,
                False,
                PROJECT_ROOT,
                holders_fn=lambda _: [42],
                command_fn=lambda _: MONITOR_COMMAND,
            )

    def test_never_terminates_unrelated_holder(self) -> None:
        terminated: list[int] = []
        with self.assertRaisesRegex(PortBusyError, "PID 77"):
            prepare_panel_port(
                PORT,
                True,
                PROJECT_ROOT,
                holders_fn=lambda _: [77],
                command_fn=lambda _: "screen /dev/cu.usbserial-1110 115200",
                terminate_fn=terminated.append,
            )
        self.assertEqual(terminated, [])

    def test_owned_monitor_is_not_force_killed_after_timeout(self) -> None:
        terminated: list[int] = []
        with redirect_stderr(io.StringIO()):
            with self.assertRaisesRegex(PortBusyError, "not force-killed"):
                prepare_panel_port(
                    PORT,
                    True,
                    PROJECT_ROOT,
                    holders_fn=lambda _: [42],
                    command_fn=lambda _: MONITOR_COMMAND,
                    terminate_fn=terminated.append,
                    sleep_fn=lambda _: None,
                    wait_attempts=2,
                )
        self.assertEqual(terminated, [42])

    def test_rejects_unsafe_port(self) -> None:
        with self.assertRaisesRegex(PortBusyError, "Unsafe"):
            prepare_panel_port(
                "/dev/cu.usbmodem11201",
                True,
                PROJECT_ROOT,
            )


if __name__ == "__main__":
    unittest.main()
