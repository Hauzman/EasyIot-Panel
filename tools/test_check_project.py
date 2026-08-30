import importlib.util
from pathlib import Path
import unittest


MODULE_PATH = Path(__file__).with_name("check_project.py")
SPEC = importlib.util.spec_from_file_location("check_project", MODULE_PATH)
assert SPEC and SPEC.loader
check_project = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(check_project)


class SensitiveLogCheckTests(unittest.TestCase):
    def test_rejects_password_argument(self):
        calls = check_project.unsafe_firmware_log_calls(
            'ESP_LOGI(TAG, "value=%s", request.password);'
        )
        self.assertEqual(len(calls), 1)

    def test_rejects_full_ssid_argument(self):
        calls = check_project.unsafe_firmware_log_calls(
            'ESP_LOGI(TAG, "network=%s", credentials.ssid);'
        )
        self.assertEqual(len(calls), 1)

    def test_allows_safe_literal_policy_message(self):
        calls = check_project.unsafe_firmware_log_calls(
            'ESP_LOGI(TAG, "Passwords are never logged");'
        )
        self.assertEqual(calls, [])

    def test_allows_redacted_non_identity_values(self):
        calls = check_project.unsafe_firmware_log_calls(
            'ESP_LOGI(TAG, "[ACTUATOR] State: %ld", (long)actual_state);'
        )
        self.assertEqual(calls, [])


class VsCodeWorkflowTests(unittest.TestCase):
    def valid_workflow(self):
        tasks = {
            "tasks": [
                {
                    "label": "Build",
                    "command": "make build",
                    "group": {"kind": "build", "isDefault": True},
                },
                {"label": "Flash", "command": "make flash-panel"},
            ]
        }
        settings = {
            "VsCodeTaskButtons.tasks": [
                {"label": "Build", "task": "Build"},
                {"label": "Flash", "task": "Flash"},
            ],
            "idf.extensionActivationMode": "never",
            "idf.enableStatusBar": False,
            "cmake.configureOnOpen": False,
            "cmake.automaticReconfigure": False,
            "cmake.options.statusBarVisibility": "hidden",
        }
        return tasks, settings

    def test_accepts_safe_selected_port_workflow(self):
        tasks, settings = self.valid_workflow()
        self.assertEqual(check_project.vscode_workflow_errors(tasks, settings), [])

    def test_rejects_missing_button_task(self):
        tasks, settings = self.valid_workflow()
        settings["VsCodeTaskButtons.tasks"].append(
            {"label": "Broken", "task": "Missing"}
        )
        errors = check_project.vscode_workflow_errors(tasks, settings)
        self.assertTrue(any("missing task" in error for error in errors))

    def test_rejects_fixed_or_rp2040_port(self):
        tasks, settings = self.valid_workflow()
        tasks["tasks"][1]["command"] = (
            "make flash-panel PANEL_PORT=/dev/cu.usbmodem11201"
        )
        errors = check_project.vscode_workflow_errors(tasks, settings)
        self.assertTrue(any("USB path" in error for error in errors))

if __name__ == "__main__":
    unittest.main()
