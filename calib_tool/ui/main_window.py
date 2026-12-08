import os
import queue
import tkinter.messagebox as messagebox

import customtkinter as ctk
from PIL import Image

from calib_tool.core.controller import (
    ST_CONNECTING,
    ST_DISCONNECTED,
    ST_SAVING,
    ST_SETUP,
    CalibController,
)
from calib_tool.core.models import adc_to_duty, adc_to_voltage
from calib_tool.utils.path_helper import get_asset_path

# ==============================================================================
# COLOR PALETTE: Premium Dark Industrial Dashboard
# ==============================================================================
COLOR_MAIN_BG = "#141820"
COLOR_HEADER = "#1C222C"
COLOR_ADC_CARD = "#232B36"
COLOR_LOG_BG = "#10151C"
COLOR_INPUT_BG = "#303B49"
COLOR_BORDER = "#394655"

COLOR_PRIMARY_BLUE = "#2589E6"
COLOR_SECONDARY_BLUE = "#286FA8"
COLOR_SECONDARY_BLUE_HOVER = "#3484C7"
COLOR_SUCCESS_GREEN = "#238B56"
COLOR_SUCCESS_GREEN_HOVER = "#1D7246"

COLOR_PRIMARY_TEXT = "#F0F4F8"
COLOR_SECONDARY_TEXT = "#A6B4C3"
COLOR_SILVER_TEXT = "#D8E2EC"

COLOR_WARNING = "#E9A23B"
COLOR_ERROR = "#E36A6A"
COLOR_SUCCESS = "#4CC38A"
COLOR_DEBUG = "#7D91A8"

STATE_TEXT = {
    ST_DISCONNECTED: ("Disconnected", COLOR_SECONDARY_TEXT),
    ST_CONNECTING: ("Connecting...", COLOR_WARNING),
    ST_SETUP: ("SETUP - Motors Stopped", COLOR_SUCCESS),
    ST_SAVING: ("Saving to EEPROM...", COLOR_WARNING),
}

LOG_COLORS = {
    "info": COLOR_SECONDARY_TEXT,  # #A6B4C3
    "ok": COLOR_SUCCESS,           # #4CC38A
    "warn": COLOR_WARNING,         # #E9A23B
    "error": COLOR_ERROR,          # #E36A6A
    "debug": COLOR_DEBUG,          # #7D91A8
}


class ChannelPanel(ctk.CTkFrame):
    """Symmetric ADC Channel Card: Industrial Dashboard styling."""

    def __init__(self, master, title: str, on_set):
        super().__init__(
            master,
            fg_color=COLOR_ADC_CARD,
            border_color=COLOR_BORDER,
            border_width=1,
            corner_radius=10,
        )
        self.title = title
        self.live = 0
        self.has_live = False
        self.min_var = ctk.StringVar(value="")
        self.max_var = ctk.StringVar(value="")

        # Title Header
        ctk.CTkLabel(
            self,
            text=title,
            font=ctk.CTkFont(family="Segoe UI", size=14, weight="bold"),
            text_color=COLOR_PRIMARY_TEXT,
        ).grid(row=0, column=0, columnspan=2, padx=16, pady=(14, 4), sticky="w")

        # Big ADC Value
        self.adc_label = ctk.CTkLabel(
            self,
            text="ADC: ---",
            font=ctk.CTkFont(family="Segoe UI", size=28, weight="bold"),
            text_color=COLOR_PRIMARY_TEXT,
        )
        self.adc_label.grid(row=1, column=0, columnspan=2, padx=16, sticky="w")

        # Sub-label: Voltage / Estimated PWM
        self.sub_label = ctk.CTkLabel(
            self,
            text="-.-- V  |  PWM: --%",
            font=ctk.CTkFont(family="Segoe UI", size=13),
            text_color=COLOR_SECONDARY_TEXT,
        )
        self.sub_label.grid(row=2, column=0, columnspan=2, padx=16, pady=(0, 4), sticky="w")

        # Progress Bar: Electric Blue with dark slate track
        self.bar = ctk.CTkProgressBar(
            self,
            progress_color=COLOR_PRIMARY_BLUE,
            fg_color=COLOR_BORDER,
            height=12,
            corner_radius=6,
        )
        self.bar.set(0)
        self.bar.grid(row=3, column=0, columnspan=2, padx=16, pady=8, sticky="ew")

        # Min / Max section
        ctk.CTkLabel(
            self,
            text="Min",
            font=ctk.CTkFont(family="Segoe UI", size=12, weight="bold"),
            text_color=COLOR_SECONDARY_TEXT,
        ).grid(row=4, column=0, padx=16, pady=(4, 2), sticky="w")

        ctk.CTkLabel(
            self,
            text="Max",
            font=ctk.CTkFont(family="Segoe UI", size=12, weight="bold"),
            text_color=COLOR_SECONDARY_TEXT,
        ).grid(row=4, column=1, padx=16, pady=(4, 2), sticky="w")

        self.min_entry = ctk.CTkEntry(
            self,
            textvariable=self.min_var,
            width=105,
            height=32,
            justify="center",
            fg_color=COLOR_INPUT_BG,
            border_color=COLOR_BORDER,
            border_width=1,
            text_color=COLOR_PRIMARY_TEXT,
            font=ctk.CTkFont(family="Segoe UI", size=13),
            corner_radius=6,
        )
        self.max_entry = ctk.CTkEntry(
            self,
            textvariable=self.max_var,
            width=105,
            height=32,
            justify="center",
            fg_color=COLOR_INPUT_BG,
            border_color=COLOR_BORDER,
            border_width=1,
            text_color=COLOR_PRIMARY_TEXT,
            font=ctk.CTkFont(family="Segoe UI", size=13),
            corner_radius=6,
        )
        self.min_entry.grid(row=5, column=0, padx=12, pady=2, sticky="ew")
        self.max_entry.grid(row=5, column=1, padx=12, pady=2, sticky="ew")

        # Set Buttons
        self.set_min_btn = ctk.CTkButton(
            self,
            text="Set Min",
            width=105,
            height=32,
            fg_color=COLOR_SECONDARY_BLUE,
            hover_color=COLOR_SECONDARY_BLUE_HOVER,
            text_color=COLOR_PRIMARY_TEXT,
            font=ctk.CTkFont(family="Segoe UI", size=12, weight="bold"),
            corner_radius=6,
            command=lambda: on_set(self, "min"),
        )
        self.set_max_btn = ctk.CTkButton(
            self,
            text="Set Max",
            width=105,
            height=32,
            fg_color=COLOR_SECONDARY_BLUE,
            hover_color=COLOR_SECONDARY_BLUE_HOVER,
            text_color=COLOR_PRIMARY_TEXT,
            font=ctk.CTkFont(family="Segoe UI", size=12, weight="bold"),
            corner_radius=6,
            command=lambda: on_set(self, "max"),
        )
        self.set_min_btn.grid(row=6, column=0, padx=12, pady=(6, 14), sticky="ew")
        self.set_max_btn.grid(row=6, column=1, padx=12, pady=(6, 14), sticky="ew")
        self.columnconfigure((0, 1), weight=1)

    def _calc_duty(self, val: int) -> str:
        """Calculate PWM duty percentage if Min/Max values are valid."""
        try:
            vmin = int(self.min_var.get().strip())
            vmax = int(self.max_var.get().strip())
            if vmin < vmax:
                duty = adc_to_duty(val, vmin, vmax)
                return f"{duty}%"
        except (ValueError, TypeError):
            pass
        return "--%"

    def _refresh_sub_label(self) -> None:
        if not self.has_live:
            self.sub_label.configure(text="-.-- V  |  PWM: --%")
            return
        volt = adc_to_voltage(self.live)
        duty_str = self._calc_duty(self.live)
        self.sub_label.configure(text=f"{volt:.2f} V  |  PWM: {duty_str}")

    def update_live(self, value: int) -> None:
        self.live = value
        self.has_live = True
        self.adc_label.configure(text=f"ADC: {value}")
        self._refresh_sub_label()
        self.bar.set(max(0, min(1023, value)) / 1023.0)

    def set_values(self, vmin: int, vmax: int) -> None:
        self.min_var.set(str(vmin))
        self.max_var.set(str(vmax))
        self._refresh_sub_label()

    def set_enabled(self, enabled: bool) -> None:
        st = "normal" if enabled else "disabled"
        for w in (self.min_entry, self.max_entry, self.set_min_btn, self.set_max_btn):
            w.configure(state=st)

    def reset(self) -> None:
        self.has_live = False
        self.adc_label.configure(text="ADC: ---")
        self.sub_label.configure(text="-.-- V  |  PWM: --%")
        self.bar.set(0)


class CalibApp(ctk.CTk):
    def __init__(self, controller: CalibController = None):
        super().__init__()
        ctk.set_appearance_mode("dark")
        self.title("Zomboni Calibration Tool")

        # Center window perfectly on the screen with increased width (930px) for spacious header
        app_w = 930
        app_h = 700
        scr_w = self.winfo_screenwidth()
        scr_h = self.winfo_screenheight()
        pos_x = max(0, (scr_w - app_w) // 2)
        pos_y = max(0, (scr_h - app_h) // 2)
        self.geometry(f"{app_w}x{app_h}+{pos_x}+{pos_y}")
        self.minsize(880, 640)
        self.configure(fg_color=COLOR_MAIN_BG)

        # Set window icon (both crisp PhotoImage for taskbar/titlebar and native Windows .ico)
        png_icon_path = get_asset_path("app_icon.png")
        if png_icon_path and os.path.exists(png_icon_path):
            try:
                from PIL import ImageTk
                self._icon_photo = ImageTk.PhotoImage(file=png_icon_path)
                self.iconphoto(True, self._icon_photo)
            except Exception:
                pass

        ico_path = get_asset_path("app_icon.ico")
        if ico_path and os.path.exists(ico_path):
            try:
                self.iconbitmap(ico_path)
            except Exception:
                pass

        self.ctrl = controller or CalibController()
        self.app_state = ST_DISCONNECTED

        # ======================================================================
        # 1. HEADER (Top Industrial Bar)
        # ======================================================================
        header = ctk.CTkFrame(
            self,
            fg_color=COLOR_HEADER,
            border_color=COLOR_BORDER,
            border_width=1,
            corner_radius=10,
        )
        header.pack(fill="x", padx=14, pady=(12, 8))

        # ---- Left: Zomboni Logo & Application Title
        left_header = ctk.CTkFrame(header, fg_color="transparent")
        left_header.pack(side="left", padx=12, pady=10)

        # Vehicle Thumbnail Icon
        self.header_vehicle_img = None
        img_path = get_asset_path("HDplus_zamboni.png") or get_asset_path("HDplus_zamboni.webp")
        if img_path and os.path.exists(img_path):
            try:
                pil_img = Image.open(img_path)
                self.header_vehicle_img = ctk.CTkImage(light_image=pil_img, dark_image=pil_img, size=(44, 42))
                img_lbl = ctk.CTkLabel(left_header, image=self.header_vehicle_img, text="")
                img_lbl.pack(side="left", padx=(0, 10))
            except Exception:
                pass

        title_box = ctk.CTkFrame(left_header, fg_color="transparent")
        title_box.pack(side="left")
        ctk.CTkLabel(
            title_box,
            text="ZOMBONI CALIBRATION TOOL",
            font=ctk.CTkFont(family="Segoe UI", size=15, weight="bold"),
            text_color=COLOR_PRIMARY_TEXT,
        ).pack(anchor="w")

        # ---- Right: Brand Logo Thiendanglamgi (Pack FIRST on right to guarantee it is NEVER clipped)
        right_header = ctk.CTkFrame(header, fg_color="transparent")
        right_header.pack(side="right", padx=12, pady=10)

        brand_badge = ctk.CTkFrame(
            right_header,
            fg_color="#000000",
            border_color=COLOR_BORDER,
            border_width=1,
            corner_radius=8,
        )
        brand_badge.pack()

        brand_label = ctk.CTkLabel(
            brand_badge,
            text=" Thiendanglamgi   ",
            text_color="#FFFFFF",
            font=ctk.CTkFont(family="Segoe UI", size=14, weight="bold", slant="italic"),
        )
        brand_label.pack(padx=(16, 20), pady=6)

        # ---- Center: Connection Controls & Status Dot
        center_header = ctk.CTkFrame(header, fg_color="transparent")
        center_header.pack(side="left", fill="x", expand=True, padx=8)

        self.connect_btn = ctk.CTkButton(
            center_header,
            text="Connect",
            width=100,
            height=32,
            fg_color=COLOR_PRIMARY_BLUE,
            hover_color=COLOR_SECONDARY_BLUE_HOVER,
            text_color=COLOR_PRIMARY_TEXT,
            font=ctk.CTkFont(family="Segoe UI", size=12, weight="bold"),
            corner_radius=6,
            command=self._on_connect,
        )
        self.connect_btn.pack(side="left", padx=4)

        self.disconnect_btn = ctk.CTkButton(
            center_header,
            text="Disconnect",
            width=100,
            height=32,
            fg_color=COLOR_INPUT_BG,
            hover_color=COLOR_BORDER,
            text_color=COLOR_PRIMARY_TEXT,
            font=ctk.CTkFont(family="Segoe UI", size=12, weight="bold"),
            corner_radius=6,
            command=self._on_disconnect,
        )
        self.disconnect_btn.pack(side="left", padx=4)

        self.status_dot = ctk.CTkLabel(
            center_header,
            text="●",
            font=ctk.CTkFont(size=18),
            text_color=COLOR_SECONDARY_TEXT,
        )
        self.status_dot.pack(side="left", padx=(10, 4))

        self.status_label = ctk.CTkLabel(
            center_header,
            text="Disconnected",
            font=ctk.CTkFont(family="Segoe UI", size=12, weight="bold"),
            text_color=COLOR_SECONDARY_TEXT,
        )
        self.status_label.pack(side="left")

        # ======================================================================
        # 2. TWO SYMMETRIC ADC CARDS
        # ======================================================================
        mid = ctk.CTkFrame(self, fg_color="transparent")
        mid.pack(fill="x", padx=14, pady=4)
        mid.columnconfigure((0, 1), weight=1, uniform="adc_card")

        # Card 1: ADC1 - QUẠT
        self.ch1 = ChannelPanel(mid, "ADC1 - QUẠT", self._on_set)
        self.ch1.grid(row=0, column=0, padx=(0, 6), sticky="nsew")

        # Card 2: ADC2 - ĐỘNG CƠ BÁNH XE
        self.ch2 = ChannelPanel(mid, "ADC2 - ĐỘNG CƠ BÁNH XE", self._on_set)
        self.ch2.grid(row=0, column=1, padx=(6, 0), sticky="nsew")

        # ======================================================================
        # 3. SAVE CALIBRATION BUTTON (Emerald Green, Below ADC Cards)
        # ======================================================================
        self.save_btn = ctk.CTkButton(
            self,
            text="Save Calibration",
            height=44,
            fg_color=COLOR_SUCCESS_GREEN,
            hover_color=COLOR_SUCCESS_GREEN_HOVER,
            text_color=COLOR_PRIMARY_TEXT,
            font=ctk.CTkFont(family="Segoe UI", size=15, weight="bold"),
            corner_radius=8,
            command=self._on_save,
        )
        self.save_btn.pack(fill="x", padx=14, pady=(8, 10))

        # ======================================================================
        # 4. ACTIVITY LOG (Modern Developer Terminal: 30-35% Height)
        # ======================================================================
        log_frame = ctk.CTkFrame(
            self,
            fg_color=COLOR_LOG_BG,
            border_color=COLOR_BORDER,
            border_width=1,
            corner_radius=10,
        )
        log_frame.pack(fill="both", expand=True, padx=14, pady=(0, 14))

        # Terminal Header Bar
        log_header = ctk.CTkFrame(log_frame, fg_color="#18202B", corner_radius=8, height=32)
        log_header.pack(fill="x", padx=4, pady=(4, 2))

        # Left decor: 3 terminal dots + Title
        dots_box = ctk.CTkFrame(log_header, fg_color="transparent")
        dots_box.pack(side="left", padx=8, pady=4)

        for col in [COLOR_ERROR, COLOR_WARNING, COLOR_SUCCESS]:
            ctk.CTkLabel(dots_box, text="●", font=ctk.CTkFont(size=11), text_color=col).pack(side="left", padx=2)

        ctk.CTkLabel(
            log_header,
            text=" Activity Log",
            font=ctk.CTkFont(family="Consolas", size=12, weight="bold"),
            text_color=COLOR_PRIMARY_TEXT,
        ).pack(side="left", padx=4)

        ctk.CTkLabel(
            log_header,
            text="Developer Terminal  ",
            font=ctk.CTkFont(family="Consolas", size=11),
            text_color=COLOR_DEBUG,
        ).pack(side="right", padx=8)

        # Textbox with Monospace font and syntax coloring
        self.log_box = ctk.CTkTextbox(
            log_frame,
            fg_color=COLOR_LOG_BG,
            text_color=COLOR_SECONDARY_TEXT,
            font=ctk.CTkFont(family="Consolas", size=12),
        )
        self.log_box.pack(fill="both", expand=True, padx=8, pady=(2, 8))

        for lvl, col in LOG_COLORS.items():
            self.log_box.tag_config(lvl, foreground=col)
        self.log_box.configure(state="disabled")

        self.protocol("WM_DELETE_WINDOW", self._on_close)
        self._apply_state(ST_DISCONNECTED)
        self.after(50, self._pump_events)

    # ------------------------------------------------------------ helpers
    def _log(self, msg: str, level: str = "info") -> None:
        self.log_box.configure(state="normal")
        self.log_box.insert("end", msg + "\n", level)
        self.log_box.see("end")
        self.log_box.configure(state="disabled")

    def _apply_state(self, state: str) -> None:
        self.app_state = state
        text, color = STATE_TEXT[state]
        self.status_label.configure(text=text)
        self.status_dot.configure(text_color=color)
        in_setup = state == ST_SETUP
        self.connect_btn.configure(state="normal" if state == ST_DISCONNECTED else "disabled")
        self.disconnect_btn.configure(state="normal" if in_setup else "disabled")
        self.save_btn.configure(state="normal" if in_setup else "disabled")
        for ch in (self.ch1, self.ch2):
            ch.set_enabled(in_setup)
            if state == ST_DISCONNECTED:
                ch.reset()

    def _pump_events(self) -> None:
        try:
            if not self.winfo_exists():
                return
        except Exception:
            return

        try:
            while True:
                ev = self.ctrl.events.get_nowait()
                self._handle_event(ev)
        except queue.Empty:
            pass

        try:
            if self.winfo_exists():
                self.after(50, self._pump_events)
        except Exception:
            pass

    def _handle_event(self, ev: tuple) -> None:
        kind = ev[0]
        if kind == "state":
            self._apply_state(ev[1])
        elif kind == "log":
            self._log(ev[1], ev[2])
        elif kind == "snapshot":
            snap = ev[1]
            self.ch1.update_live(snap.live1)
            self.ch2.update_live(snap.live2)
        elif kind == "config":
            snap = ev[1]
            self.ch1.set_values(snap.min1, snap.max1)
            self.ch2.set_values(snap.min2, snap.max2)
        elif kind == "error":
            # Re-enable Save button if still in SETUP state
            if self.app_state == ST_SETUP:
                self.save_btn.configure(state="normal")
            messagebox.showerror(ev[1], ev[2])
        elif kind == "saved":
            messagebox.showinfo("Save Successful", ev[1] + "\n\nMCU has returned to NORMAL MODE.")

    # ----------------------------------------------------------- callbacks
    def _on_connect(self) -> None:
        self.connect_btn.configure(state="disabled")
        self.ctrl.submit("connect")

    def _on_disconnect(self) -> None:
        if self.app_state != ST_SETUP:
            self.ctrl.submit("disconnect")
            return

        ans = messagebox.askyesnocancel(
            "Disconnect",
            "How would you like to disconnect ST-Link?\n\n"
            "• YES: Exit SETUP, motors RESUME with existing config.\n"
            "• NO: Keep SETUP, motors stay STOPPED (safe).\n"
            "• CANCEL: Stay in SETUP.",
        )
        if ans is None:
            return
        if ans:
            self.ctrl.submit("exit_setup")
        else:
            self.ctrl.submit("disconnect")

    def _on_set(self, panel: ChannelPanel, which: str) -> None:
        if self.app_state != ST_SETUP or not panel.has_live:
            self._log("No realtime ADC value available.", "error")
            return
        (panel.min_var if which == "min" else panel.max_var).set(str(panel.live))
        panel._refresh_sub_label()
        self._log(f"[{panel.title}] Set {which.upper()} = {panel.live}")

    def _on_save(self) -> None:
        try:
            vals = [int(v.get().strip()) for v in (self.ch1.min_var, self.ch1.max_var, self.ch2.min_var, self.ch2.max_var)]
        except ValueError:
            messagebox.showerror("Invalid Input", "Min and Max values must be integers.")
            return
        self.save_btn.configure(state="disabled")
        self.ctrl.submit("save", *vals)

    def _on_close(self) -> None:
        if self.app_state == ST_SETUP:
            ans = messagebox.askyesnocancel(
                "Exit",
                "MCU is currently in SETUP mode (motors stopped).\n\n"
                "Yes: Exit SETUP, keep current configuration, resume motors.\n"
                "No: Close application, MCU remains in SETUP (motors stopped).\n"
                "Cancel: Stay.",
            )
            if ans is None:
                return
            if ans:
                self.ctrl.submit("exit_setup")
        elif self.app_state in (ST_CONNECTING, ST_SAVING):
            if not messagebox.askyesno("Exit", "Operation in progress. Are you sure you want to exit?"):
                return
        self.ctrl.shutdown()
        self.destroy()
