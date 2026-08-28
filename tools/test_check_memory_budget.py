import unittest

from tools.check_memory_budget import (
    MIN_DIRAM_REMAIN,
    MIN_EXTERNAL_BSS,
    external_bss_size,
    validate,
)


class MemoryBudgetTests(unittest.TestCase):
    def test_reads_external_bss_hex_size(self):
        text = ".ext_ram.bss    0x000000003c160000    0x10a0c\n"
        self.assertEqual(external_bss_size(text), 0x10A0C)

    def test_rejects_missing_external_bss(self):
        with self.assertRaises(ValueError):
            external_bss_size(".dram0.bss 0x0 0x10\n")

    def test_accepts_budgets_at_limits(self):
        self.assertEqual(
            validate({"diram_remain": MIN_DIRAM_REMAIN}, MIN_EXTERNAL_BSS), []
        )

    def test_reports_both_budget_regressions(self):
        errors = validate(
            {"diram_remain": MIN_DIRAM_REMAIN - 1}, MIN_EXTERNAL_BSS - 1
        )
        self.assertEqual(len(errors), 2)
        self.assertIn("D/IRAM", errors[0])
        self.assertIn("external BSS", errors[1])


if __name__ == "__main__":
    unittest.main()
