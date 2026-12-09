"""Unit test for custom dialogs in calib_tool."""

import unittest
from unittest.mock import patch
import customtkinter as ctk

from calib_tool.ui.dialogs import (
    ModernDialog,
    ask_close_busy,
    ask_close_in_setup,
    ask_disconnect,
    show_error,
    show_info,
    show_success,
)


class TestDialogs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.root = ctk.CTk()
        cls.root.withdraw()

    @classmethod
    def tearDownClass(cls):
        try:
            cls.root.destroy()
        except Exception:
            pass

    def test_show_info_and_success_and_error(self):
        with patch.object(ModernDialog, "show", return_value=True):
            self.assertTrue(show_info(self.root, "Test Info", "Detail message"))
            self.assertTrue(show_success(self.root, "Test Success", "Saved successfully"))
            self.assertTrue(show_error(self.root, "Test Error", "Error details"))

    def test_ask_disconnect(self):
        with patch.object(ModernDialog, "show", return_value="resume"):
            self.assertEqual(ask_disconnect(self.root), "resume")

        with patch.object(ModernDialog, "show", return_value="keep_stop"):
            self.assertEqual(ask_disconnect(self.root), "keep_stop")

        with patch.object(ModernDialog, "show", return_value=None):
            self.assertIsNone(ask_disconnect(self.root))

    def test_ask_close_in_setup(self):
        with patch.object(ModernDialog, "show", return_value="resume"):
            self.assertEqual(ask_close_in_setup(self.root), "resume")

        with patch.object(ModernDialog, "show", return_value="keep_stop"):
            self.assertEqual(ask_close_in_setup(self.root), "keep_stop")

        with patch.object(ModernDialog, "show", return_value=None):
            self.assertIsNone(ask_close_in_setup(self.root))

    def test_ask_close_busy(self):
        with patch.object(ModernDialog, "show", return_value=True):
            self.assertTrue(ask_close_busy(self.root))

        with patch.object(ModernDialog, "show", return_value=False):
            self.assertFalse(ask_close_busy(self.root))

    def test_dialog_instance_init_and_choose(self):
        dlg = ModernDialog(
            parent=self.root,
            title="Smoke Test Dialog",
            message="Testing internal init and choose",
            dialog_type="info",
            buttons=[{"text": "OK", "value": 123, "style": "primary"}],
        )
        dlg.update()
        dlg._choose(456)
        self.assertEqual(dlg.result, 456)


if __name__ == "__main__":
    unittest.main()
