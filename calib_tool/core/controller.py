"""
Bo dieu phoi (controller) chay tren 1 luong nen rieng.

Moi thao tac voi ST-Link/OpenOCD (blocking) deu thuc hien trong luong nay de GUI
khong bi treo. Controller TAI SU DUNG nguyen STLinkSwimDriver va models hien co.
GUI chi giao tiep qua hang doi lenh (submit) va hang doi su kien (events).
"""
import queue
import threading
import time
from typing import Any, Callable, Optional

from calib_tool.core.models import (
    STATUS_IN_SETUP,
    STATUS_PARAM_ERR,
    STATUS_PARAM_OK,
    DeviceSnapshot,
    validate_calibration,
)

# Trang thai
ST_DISCONNECTED = "DISCONNECTED"
ST_CONNECTING = "CONNECTING"
ST_SETUP = "SETUP"
ST_SAVING = "SAVING"

# So lan doc that bai lien tiep truoc khi coi la mat ket noi (~5s - 6s chong nhieu dot bien)
MAX_POLL_FAILURES = 25
# So lan doc lai trang thai khi MCU chua kip xu ly CMD_DONE
SAVE_STATUS_RETRIES = 8
SAVE_RETRY_DELAY_S = 0.1


class CalibController:
    def __init__(
        self,
        driver_factory: Optional[Callable[[], Any]] = None,
        poll_interval: float = 0.25,
    ):
        self._driver_factory = driver_factory
        self._driver = None
        self._poll_interval = poll_interval
        self._cmds: "queue.Queue[tuple]" = queue.Queue()
        self.events: "queue.Queue[tuple]" = queue.Queue()
        self.state = ST_DISCONNECTED
        self._poll_failures = 0
        self._thread = threading.Thread(target=self._run, name="calib-worker", daemon=True)
        self._thread.start()

    # ------------------------------------------------------------------ API
    def submit(self, name: str, *args) -> None:
        self._cmds.put((name, *args))

    def shutdown(self) -> None:
        self._cmds.put(("quit",))
        self._thread.join(timeout=5.0)

    # ------------------------------------------------------------- internals
    def _emit(self, kind: str, *payload) -> None:
        self.events.put((kind, *payload))

    def _log(self, msg: str, level: str = "info") -> None:
        self._emit("log", msg, level)

    def _set_state(self, state: str) -> None:
        self.state = state
        self._emit("state", state)

    def _run(self) -> None:
        while True:
            timeout = self._poll_interval if self.state == ST_SETUP else None
            try:
                cmd = self._cmds.get(timeout=timeout)
            except queue.Empty:
                self._poll()
                continue

            name = cmd[0]
            try:
                if name == "quit":
                    self._drop_driver()
                    return
                if name == "connect":
                    self._do_connect()
                elif name == "save":
                    self._do_save(*cmd[1:])
                elif name == "exit_setup":
                    self._do_exit_setup()
                elif name == "disconnect":
                    self._do_disconnect()
            except Exception as exc:  # khong de luong nen chet
                self._log(f"Lỗi không mong đợi: {exc}", "error")
                self._connection_lost("Lỗi nội bộ, đã ngắt kết nối.")

    def _drop_driver(self) -> None:
        if self._driver is not None:
            try:
                self._driver.disconnect()
            except Exception:
                pass
            self._driver = None

    def _do_connect(self) -> None:
        if self.state != ST_DISCONNECTED:
            return
        self._set_state(ST_CONNECTING)
        self._log("Connecting to ST-Link...")
        if self._driver_factory is not None:
            drv = self._driver_factory()
        else:
            from calib_tool.driver.stlink_swim import STLinkSwimDriver
            drv = STLinkSwimDriver()

        ok, msg, _snap = drv.connect()
        if not ok:
            self._log(msg, "error")
            drv.disconnect()
            self._set_state(ST_DISCONNECTED)
            self._emit("error", "Connection Failed", msg)
            return
        self._log(msg, "ok")

        self._log("Sending ENTER_SETUP command...")
        ok, msg, snap = drv.enter_setup()
        if not ok:
            # Khong xac nhan duoc SETUP -> khong tiep tuc, tra MCU ve trang thai ban dau
            self._log(msg, "error")
            drv.disconnect()
            self._set_state(ST_DISCONNECTED)
            self._emit("error", "Failed to Enter SETUP", msg)
            return

        self._driver = drv
        self._poll_failures = 0
        self._log(msg, "ok")
        self._set_state(ST_SETUP)
        if snap:
            self._emit("snapshot", snap)
            self._emit("config", snap)

    def _poll(self) -> None:
        if self.state != ST_SETUP or self._driver is None:
            return
        snap = self._driver.read_snapshot()
        if snap is None or not self._driver.is_connected:
            self._poll_failures += 1
            if self._poll_failures >= MAX_POLL_FAILURES:
                self._connection_lost(
                    "Lost connection to ST-Link/STM8! Motors remain locked if MCU is in SETUP; "
                    "please check the SWIM cable and reconnect."
                )
            return
        self._poll_failures = 0

        # CƠ CHẾ KHÓA CỨNG AN TOÀN TỨC THÌ (AUTO-RELOCK WATCHDOG):
        # Nếu MCU bị reset (ví dụ do sụt áp/nhiễu biến trở) khiến status rơi về RUN_MODE (0x0000),
        # lập tức gửi lại lệnh ENTER_SETUP để khóa cứng động cơ về 0V ngay lập tức!
        if snap.status != STATUS_IN_SETUP:
            self._driver.enter_setup()
            return

        self._emit("snapshot", snap)

    def _connection_lost(self, msg: str) -> None:
        self._drop_driver()
        self._log(msg, "error")
        self._set_state(ST_DISCONNECTED)
        self._emit("error", "Connection Lost", msg)

    def _do_save(self, min1: int, max1: int, min2: int, max2: int) -> None:
        if self.state != ST_SETUP or self._driver is None:
            self._log("Not in SETUP mode, cannot save.", "error")
            return
        ok, msg = validate_calibration(min1, max1, min2, max2)
        if not ok:
            self._log(msg, "error")
            self._set_state(ST_SETUP)
            self._emit("error", "Invalid Values", msg)
            return

        self._set_state(ST_SAVING)
        self._log("Sending configuration and saving to EEPROM...")
        ok, msg, snap = self._driver.save_calibration(min1, max1, min2, max2)

        # MCU xu ly lenh moi 20ms: neu chua kip phan hoi thi doc lai truoc khi ket luan
        retries = 0
        while not ok and snap is not None and snap.status == STATUS_IN_SETUP and retries < SAVE_STATUS_RETRIES:
            time.sleep(SAVE_RETRY_DELAY_S)
            snap = self._driver.read_snapshot()
            retries += 1
            if snap is not None and snap.status == STATUS_PARAM_OK:
                ok = True
                msg = "SAVE SUCCESSFUL! Saved to EEPROM and applied."

        if ok:
            self._log(msg, "ok")
            self._log("MCU returned to NORMAL MODE. Disconnecting ST-Link to resume motors.", "ok")
            self._drop_driver()  # disconnect() se gui 'resume'
            self._set_state(ST_DISCONNECTED)
            self._emit("saved", msg)
            return

        if snap is None or not self._driver.is_connected:
            self._connection_lost("Lost connection while saving! Configuration status unknown.")
            return

        # Luu that bai: MCU van o SETUP, dong co van bi khoa
        if snap.status == STATUS_PARAM_ERR:
            msg = "MCU reported parameter or EEPROM write error (0x0002). Motors remain locked; you may retry."
        else:
            msg = f"MCU did not acknowledge save (STATUS={hex(snap.status)}). Motors remain locked."
        self._log(msg, "error")
        self._set_state(ST_SETUP)
        self._emit("error", "Save Failed", msg)

    def _do_exit_setup(self) -> None:
        """Thoat SETUP khong sua doi gi (dung exit_setup co san cua driver)."""
        if self._driver is None:
            return
        ok, msg, _ = self._driver.exit_setup()
        self._log(msg, "ok" if ok else "error")
        self._drop_driver()
        self._set_state(ST_DISCONNECTED)

    def _do_disconnect(self) -> None:
        # Ngat ket noi ma KHONG thoat SETUP: MCU giu dong co dung
        self._drop_driver()
        self._log("Disconnected (MCU state preserved, motors remain stopped if in SETUP).")
        self._set_state(ST_DISCONNECTED)
