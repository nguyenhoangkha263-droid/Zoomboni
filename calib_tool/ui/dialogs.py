"""
Custom Dialogs / Popups for Zomboni Calibration Tool.
Styled to match the "Premium Dark Industrial Dashboard" theme.
"""

import customtkinter as ctk

# Color palette aligned with main_window.py
COLOR_MAIN_BG = "#141820"
COLOR_HEADER = "#1C222C"
COLOR_ADC_CARD = "#232B36"
COLOR_BORDER = "#394655"
COLOR_INPUT_BG = "#303B49"

COLOR_PRIMARY_BLUE = "#2589E6"
COLOR_PRIMARY_BLUE_HOVER = "#3484C7"
COLOR_SUCCESS_GREEN = "#238B56"
COLOR_SUCCESS_GREEN_HOVER = "#1D7246"
COLOR_DANGER_RED = "#B83A3A"
COLOR_DANGER_RED_HOVER = "#962D2D"
COLOR_BTN_NEUTRAL = "#2D3745"
COLOR_BTN_NEUTRAL_HOVER = "#3B4758"

COLOR_PRIMARY_TEXT = "#F0F4F8"
COLOR_SECONDARY_TEXT = "#A6B4C3"
COLOR_SILVER_TEXT = "#D8E2EC"

COLOR_ICON_SUCCESS_BG = "#163826"
COLOR_ICON_SUCCESS_FG = "#4CC38A"
COLOR_ICON_ERROR_BG = "#3D1E22"
COLOR_ICON_ERROR_FG = "#E36A6A"
COLOR_ICON_WARN_BG = "#3D2E16"
COLOR_ICON_WARN_FG = "#E9A23B"
COLOR_ICON_INFO_BG = "#1A2E44"
COLOR_ICON_INFO_FG = "#2589E6"


class ModernDialog(ctk.CTkToplevel):
    """Modern Dark Modal Dialog with smooth industrial aesthetics."""

    def __init__(
        self,
        parent,
        title: str,
        message: str,
        dialog_type: str = "info",
        buttons: list = None,
        default_value=None,
        width: int = 440,
        height: int = 210,
    ):
        super().__init__(parent)
        self.result = default_value
        self.default_value = default_value

        self.title(title)
        self.configure(fg_color=COLOR_HEADER)
        self.resizable(False, False)

        # Remove window buttons except close if possible, set modal
        self.transient(parent)

        # Center on parent window
        parent.update_idletasks()
        pw = parent.winfo_width()
        ph = parent.winfo_height()
        px = parent.winfo_rootx()
        py = parent.winfo_rooty()
        x = px + max(0, (pw - width) // 2)
        y = py + max(0, (ph - height) // 2)
        self.geometry(f"{width}x{height}+{x}+{y}")

        # Choose badge icon and colors based on type
        badges = {
            "success": ("✔", COLOR_ICON_SUCCESS_BG, COLOR_ICON_SUCCESS_FG),
            "error": ("✖", COLOR_ICON_ERROR_BG, COLOR_ICON_ERROR_FG),
            "warning": ("⚠", COLOR_ICON_WARN_BG, COLOR_ICON_WARN_FG),
            "info": ("ℹ", COLOR_ICON_INFO_BG, COLOR_ICON_INFO_FG),
            "question": ("?", COLOR_ICON_INFO_BG, COLOR_ICON_INFO_FG),
        }
        icon_char, bg_badge, fg_badge = badges.get(dialog_type, badges["info"])

        # Main container with border
        container = ctk.CTkFrame(
            self,
            fg_color=COLOR_HEADER,
            border_color=COLOR_BORDER,
            border_width=1,
            corner_radius=10,
        )
        container.pack(fill="both", expand=True, padx=6, pady=6)

        # Header Row: Icon badge + Title
        header_frame = ctk.CTkFrame(container, fg_color="transparent")
        header_frame.pack(fill="x", padx=18, pady=(16, 6))

        badge = ctk.CTkLabel(
            header_frame,
            text=icon_char,
            width=32,
            height=32,
            corner_radius=16,
            fg_color=bg_badge,
            text_color=fg_badge,
            font=ctk.CTkFont(family="Segoe UI", size=15, weight="bold"),
        )
        badge.pack(side="left", padx=(0, 12))

        title_lbl = ctk.CTkLabel(
            header_frame,
            text=title,
            font=ctk.CTkFont(family="Segoe UI", size=15, weight="bold"),
            text_color=COLOR_PRIMARY_TEXT,
            anchor="w",
        )
        title_lbl.pack(side="left", fill="x", expand=True)

        # Message Body
        msg_lbl = ctk.CTkLabel(
            container,
            text=message,
            font=ctk.CTkFont(family="Segoe UI", size=12),
            text_color=COLOR_SILVER_TEXT,
            wraplength=width - 50,
            justify="left",
            anchor="w",
        )
        msg_lbl.pack(fill="x", padx=22, pady=(4, 14))

        # Button Bar
        btn_frame = ctk.CTkFrame(container, fg_color="transparent")
        btn_frame.pack(fill="x", side="bottom", padx=18, pady=(0, 14))

        if not buttons:
            buttons = [{"text": "OK", "value": True, "style": "primary"}]

        # Render buttons from left to right (or right-aligned)
        for b in buttons:
            btn_text = b.get("text", "OK")
            btn_val = b.get("value", True)
            btn_style = b.get("style", "primary")

            if btn_style == "primary":
                fg = COLOR_PRIMARY_BLUE
                hov = COLOR_PRIMARY_BLUE_HOVER
                tc = "#FFFFFF"
                bc = COLOR_PRIMARY_BLUE
                bw = 0
            elif btn_style == "success":
                fg = COLOR_SUCCESS_GREEN
                hov = COLOR_SUCCESS_GREEN_HOVER
                tc = "#FFFFFF"
                bc = COLOR_SUCCESS_GREEN
                bw = 0
            elif btn_style == "danger":
                fg = COLOR_DANGER_RED
                hov = COLOR_DANGER_RED_HOVER
                tc = "#FFFFFF"
                bc = COLOR_DANGER_RED
                bw = 0
            elif btn_style == "cancel":
                fg = "transparent"
                hov = COLOR_ADC_CARD
                tc = COLOR_SECONDARY_TEXT
                bc = COLOR_BORDER
                bw = 1
            else:  # neutral / secondary
                fg = COLOR_BTN_NEUTRAL
                hov = COLOR_BTN_NEUTRAL_HOVER
                tc = COLOR_PRIMARY_TEXT
                bc = COLOR_BORDER
                bw = 1

            btn = ctk.CTkButton(
                btn_frame,
                text=btn_text,
                height=34,
                corner_radius=6,
                fg_color=fg,
                hover_color=hov,
                text_color=tc,
                border_color=bc,
                border_width=bw,
                font=ctk.CTkFont(family="Segoe UI", size=12, weight="bold"),
                command=lambda v=btn_val: self._choose(v),
            )
            btn.pack(side="right", padx=(6, 0), expand=False)

        # Key bindings
        self.bind("<Escape>", lambda e: self._choose(default_value))
        self.protocol("WM_DELETE_WINDOW", lambda: self._choose(default_value))

        # Focus & Grab Modal
        self.grab_set()
        self.focus_force()

    def _choose(self, value):
        self.result = value
        try:
            self.grab_release()
        except Exception:
            pass
        self.destroy()

    def show(self):
        """Wait for user interaction and return result."""
        self.wait_window()
        return self.result


# ==============================================================================
# CONVENIENCE POPUP FUNCTIONS
# ==============================================================================

def show_info(parent, title: str, message: str) -> bool:
    """Display an informational popup."""
    dlg = ModernDialog(
        parent=parent,
        title=title,
        message=message,
        dialog_type="info",
        buttons=[{"text": "OK", "value": True, "style": "primary"}],
        height=190,
    )
    return bool(dlg.show())


def show_success(parent, title: str, message: str) -> bool:
    """Display a success popup."""
    dlg = ModernDialog(
        parent=parent,
        title=title,
        message=message,
        dialog_type="success",
        buttons=[{"text": "OK", "value": True, "style": "success"}],
        height=195,
    )
    return bool(dlg.show())


def show_error(parent, title: str, message: str) -> bool:
    """Display an error popup."""
    dlg = ModernDialog(
        parent=parent,
        title=title,
        message=message,
        dialog_type="error",
        buttons=[{"text": "Dismiss", "value": True, "style": "danger"}],
        height=195,
    )
    return bool(dlg.show())


def ask_disconnect(parent) -> str:
    """
    Prompt user when disconnecting ST-Link while in SETUP mode.
    Returns:
      - 'resume': Exit SETUP and resume motors with current config
      - 'keep_stop': Keep motors safely stopped
      - None: Cancel action and remain in SETUP
    """
    msg = (
        "Motors are currently stopped in SETUP mode.\n"
        "Choose motor state before disconnecting ST-Link:"
    )
    dlg = ModernDialog(
        parent=parent,
        title="Disconnect ST-Link",
        message=msg,
        dialog_type="question",
        buttons=[
            {"text": "Cancel", "value": None, "style": "cancel"},
            {"text": "Keep Stopped", "value": "keep_stop", "style": "secondary"},
            {"text": "Resume Motors", "value": "resume", "style": "primary"},
        ],
        width=460,
        height=210,
        default_value=None,
    )
    return dlg.show()


def ask_close_in_setup(parent) -> str:
    """
    Prompt user when closing the app while MCU is in SETUP mode.
    Returns:
      - 'resume': Resume motors before exit
      - 'keep_stop': Exit while keeping motors safely stopped
      - None: Cancel exit and stay in application
    """
    msg = (
        "MCU is currently in SETUP mode (motors stopped).\n"
        "Choose motor state before exiting the application:"
    )
    dlg = ModernDialog(
        parent=parent,
        title="Exit Application",
        message=msg,
        dialog_type="warning",
        buttons=[
            {"text": "Cancel", "value": None, "style": "cancel"},
            {"text": "Exit (Keep Stopped)", "value": "keep_stop", "style": "secondary"},
            {"text": "Resume & Exit", "value": "resume", "style": "primary"},
        ],
        width=470,
        height=210,
        default_value=None,
    )
    return dlg.show()


def ask_close_busy(parent) -> bool:
    """
    Prompt user when attempting to exit during active operation (connecting / saving).
    """
    msg = "An operation is currently in progress.\nAre you sure you want to exit now?"
    dlg = ModernDialog(
        parent=parent,
        title="Exit Confirmation",
        message=msg,
        dialog_type="warning",
        buttons=[
            {"text": "Cancel", "value": False, "style": "cancel"},
            {"text": "Exit Now", "value": True, "style": "danger"},
        ],
        width=440,
        height=195,
        default_value=False,
    )
    return bool(dlg.show())
