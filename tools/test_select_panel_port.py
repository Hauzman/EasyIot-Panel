import io
import unittest

from select_panel_port import (
    PortSelectionError,
    choose_port,
    discover_ports,
    is_safe_port_name,
)


class SelectPanelPortTests(unittest.TestCase):
    def test_only_usbserial_names_are_safe(self) -> None:
        self.assertTrue(is_safe_port_name("/dev/cu.usbserial-1110"))
        self.assertFalse(is_safe_port_name("/dev/cu.usbmodem11201"))
        self.assertFalse(is_safe_port_name("/dev/cu.usbserial-1;bad"))
        self.assertFalse(is_safe_port_name("relative-port"))

    def test_discovery_filters_sorts_and_deduplicates(self) -> None:
        candidates = [
            "/dev/cu.usbserial-220",
            "/dev/cu.usbmodem2201",
            "/dev/cu.usbserial-110",
            "/dev/cu.usbserial-220",
        ]
        ports = discover_ports(lambda _: candidates, lambda _: True)
        self.assertEqual(ports, [
            "/dev/cu.usbserial-110",
            "/dev/cu.usbserial-220",
        ])

    def test_single_port_is_selected_automatically(self) -> None:
        output = io.StringIO()
        selected = choose_port(["/dev/cu.usbserial-110"], output=output)
        self.assertEqual(selected, "/dev/cu.usbserial-110")
        self.assertIn("only connected", output.getvalue())

    def test_multiple_ports_require_numbered_selection(self) -> None:
        answers = iter(["bad", "2"])
        output = io.StringIO()
        selected = choose_port(
            ["/dev/cu.usbserial-110", "/dev/cu.usbserial-220"],
            input_fn=lambda _: next(answers),
            output=output,
        )
        self.assertEqual(selected, "/dev/cu.usbserial-220")
        self.assertIn("Invalid selection", output.getvalue())
        self.assertIn("usbmodem", output.getvalue())
        self.assertIn("Select panel port", output.getvalue())
        self.assertIn("do not select an EasyIot board", output.getvalue())

    def test_interactive_prompt_never_enters_selected_path(self) -> None:
        prompts: list[str] = []
        output = io.StringIO()
        selected = choose_port(
            ["/dev/cu.usbserial-0001", "/dev/cu.usbserial-1110"],
            input_fn=lambda prompt: prompts.append(prompt) or "2",
            output=output,
        )
        self.assertEqual(selected, "/dev/cu.usbserial-1110")
        self.assertEqual(prompts, [""])
        self.assertNotIn("Select panel port", selected)

    def test_no_port_fails_closed(self) -> None:
        with self.assertRaisesRegex(PortSelectionError, "No ESP32-S3"):
            choose_port([])

    def test_unsafe_candidate_fails_closed(self) -> None:
        with self.assertRaisesRegex(PortSelectionError, "Unsafe"):
            choose_port(["/dev/cu.usbmodem11201"])


if __name__ == "__main__":
    unittest.main()
