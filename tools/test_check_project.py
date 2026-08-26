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


if __name__ == "__main__":
    unittest.main()
