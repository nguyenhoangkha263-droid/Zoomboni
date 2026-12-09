import os
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Optional, Tuple

from calib_tool.core.models import (
    CMD_DONE,
    CMD_ENTER_SETUP,
    CMD_NONE,
    STATUS_IN_SETUP,
    STATUS_PARAM_OK,
    STATUS_RUN_MODE,
    DeviceSnapshot,
)
from calib_tool.utils.path_helper import get_openocd_paths


class STLinkSwimDriver:
    """
    Trình điều khiển giao tiếp ST-Link V2 (SWIM) với STM8S003F3 qua OpenOCD TCL Server.
    Cung cấp các API đọc/ghi Mailbox SRAM thời gian thực an toàn.
    """

    def __init__(self, tcl_port: int = 6666):
        self.tcl_port = tcl_port
        self.proc: Optional[subprocess.Popen] = None
        self.sock: Optional[socket.socket] = None
        self._log_file = None
        self._log_path = Path(tempfile.gettempdir()) / f"openocd_calib_{tcl_port}.log"
        self._is_connected = False
        self._target_in_setup = False

    @property
    def is_connected(self) -> bool:
        return self._is_connected and self.proc is not None and self.proc.poll() is None

    def _send_tcl(self, cmd: str) -> str:
        """Gui lenh TCL den OpenOCD va nhan phan hoi (ket thuc boi 0x1A)"""
        if not self.sock:
            raise ConnectionError("Not connected to OpenOCD Socket.")
        
        self.sock.settimeout(2.0)
        payload = cmd.encode("utf-8") + b"\x1a"
        self.sock.sendall(payload)
        
        data = b""
        while not data.endswith(b"\x1a"):
            chunk = self.sock.recv(2048)
            if not chunk:
                raise ConnectionError("Lost connection to OpenOCD TCL server.")
            data += chunk
        return data[:-1].decode("utf-8", errors="ignore").strip()

    def _cleanup_old_openocd(self) -> None:
        """Thu gui lenh shutdown toi OpenOCD chay ngam truoc do neu cong TCL dang bi chiem."""
        try:
            s = socket.create_connection(("127.0.0.1", self.tcl_port), timeout=0.3)
            s.sendall(b"shutdown\x1a")
            s.close()
            time.sleep(0.3)
        except Exception:
            pass

    def connect(self) -> Tuple[bool, str, Optional[DeviceSnapshot]]:
        """
        Khoi dong tien trinh OpenOCD ngam va ket noi TCL socket.
        Kiem tra ket noi voi STM8 qua SWIM.
        """
        if self.is_connected:
            snap = self.read_snapshot()
            return True, "Đã kết nối sẵn sàng.", snap

        self.disconnect()
        self._cleanup_old_openocd()

        openocd_exe, scripts_dir = get_openocd_paths()
        if not openocd_exe or openocd_exe == "openocd.exe":
            return False, "OpenOCD toolset not found (tools/openocd)!", None

        # Tham so khoi chay OpenOCD (adapter speed 450 kHz toi uu chong nhieu SWIM khi xoay bien tro)
        cmd_args = [
            openocd_exe,
            "-s", scripts_dir,
            "-f", "interface/stlink.cfg",
            "-f", "target/stm8s003.cfg",
            "-c", f"tcl_port {self.tcl_port}; telnet_port disabled; gdb_port disabled; adapter speed 450; init"
        ]

        # Khong hien cua so console tren Windows
        creation_flags = 0
        if sys.platform == "win32":
            creation_flags = 0x08000000  # CREATE_NO_WINDOW

        try:
            # Ghi toan bo log OpenOCD vao file tam, tranh pipe buffer 4KB tren Windows bi tran gay treo
            self._log_file = open(self._log_path, "w", encoding="utf-8", errors="ignore")
            self.proc = subprocess.Popen(
                cmd_args,
                stdout=self._log_file,
                stderr=subprocess.STDOUT,
                creationflags=creation_flags
            )
        except Exception as e:
            return False, f"Failed to start openocd.exe: {e}", None

        # Cho OpenOCD khoi dong va bat tay ST-Link USB
        time.sleep(1.2)

        # Kiem tra tien trinh co bi thoat som do loi khong
        ret = self.proc.poll()
        if ret is not None:
            self.proc = None
            log_out = ""
            if self._log_file:
                try:
                    self._log_file.flush()
                    with open(self._log_path, "r", encoding="utf-8", errors="ignore") as f:
                        log_out = f.read()
                except Exception:
                    pass
            if "open failed" in log_out.lower() or "unable to open" in log_out.lower():
                return False, "ST-Link V2 not found! Please check the USB connection.", None
            if "examination failed" in log_out.lower() or "target not halted" in log_out.lower():
                return False, "STM8S003 not detected! Check SWIM (PD1), GND, and 3.3V power.", None
            return False, f"OpenOCD startup failed:\n{log_out[-400:]}", None

        # Ket noi TCP Socket toi 127.0.0.1:6666
        try:
            self.sock = socket.create_connection(("127.0.0.1", self.tcl_port), timeout=3.0)
            self._is_connected = True
        except Exception as e:
            self.disconnect()
            return False, f"Cannot connect to internal TCL port ({self.tcl_port}): {e}", None

        # Kiem tra doc thu Mailbox ban dau
        try:
            snapshot = self.read_snapshot()
            if snapshot is None:
                self.disconnect()
                return False, "Connected to ST-Link, but failed to read STM8 Mailbox RAM!", None
            
            self._target_in_setup = snapshot.is_in_setup
            return True, "Connected to ST-Link SWIM and STM8 successfully!", snapshot
        except Exception as e:
            self.disconnect()
            return False, f"Error reading chip information: {e}", None

    def read_snapshot(self) -> Optional[DeviceSnapshot]:
        """
        Đọc nhanh 8 word (16 bytes) từ SRAM Mailbox 0x0090.
        Thực hiện chu trình halt (wait_halt 100) -> read -> resume an toàn và ổn định.
        """
        if not self.is_connected:
            return None

        try:
            # 1. Yêu cầu halt và đợi STM8 dừng hẳn (wait_halt 100ms) để tránh lỗi target-not-halted
            self._send_tcl('capture "halt; wait_halt 100"')
            try:
                raw_mem = self._send_tcl("read_memory 0x0090 16 8")
            finally:
                # Luôn luôn đảm bảo MCU được resume kể cả khi đọc bộ nhớ bị lỗi
                try:
                    self._send_tcl('capture "resume"')
                except Exception:
                    pass

            # Parse cac so 16-bit
            tokens = raw_mem.strip().split()
            if len(tokens) >= 8:
                cmd = int(tokens[0], 16)
                status = int(tokens[1], 16)
                min1 = int(tokens[2], 16)
                max1 = int(tokens[3], 16)
                min2 = int(tokens[4], 16)
                max2 = int(tokens[5], 16)
                live1 = int(tokens[6], 16)
                live2 = int(tokens[7], 16)

                snap = DeviceSnapshot(
                    cmd=cmd,
                    status=status,
                    min1=min1,
                    max1=max1,
                    min2=min2,
                    max2=max2,
                    live1=live1,
                    live2=live2,
                )
                self._target_in_setup = snap.is_in_setup
                return snap
            return None
        except (ConnectionError, BrokenPipeError, socket.error):
            self._is_connected = False
            return None
        except Exception:
            return None

    def enter_setup(self) -> Tuple[bool, str, Optional[DeviceSnapshot]]:
        """
        Gửi lệnh CMD_ENTER_SETUP (0x0001) xuống STM8.
        MCU lập tức dừng PWM = 0% cho cả 2 động cơ và phản hồi STATUS_IN_SETUP (0x00AA).
        """
        if not self.is_connected:
            return False, "Not connected to device!", None

        try:
            # 1. Ghi lenh 0x0001 vao Mailbox CMD (0x0090)
            self._send_tcl('capture "halt; wait_halt 100"')
            try:
                self._send_tcl("mwh 0x0090 0x0001")
            finally:
                try:
                    self._send_tcl('capture "resume"')
                except Exception:
                    pass

            # 2. Doi MCU xu ly (toi thieu 80ms)
            time.sleep(0.1)

            # 3. Kiem tra phan hoi STATUS (0x0092)
            snap = self.read_snapshot()
            if snap and snap.status == STATUS_IN_SETUP:
                self._target_in_setup = True
                return True, "MCU entered SETUP mode (0x00AA). Motors stopped safely!", snap
            elif snap:
                return False, f"MCU has not entered SETUP (Current status: {hex(snap.status)})", snap
            else:
                return False, "No response from MCU after SETUP command!", None
        except Exception as e:
            return False, f"Error sending ENTER_SETUP command: {e}", None

    def save_calibration(self, min1: int, max1: int, min2: int, max2: int) -> Tuple[bool, str, Optional[DeviceSnapshot]]:
        """
        Ghi 4 tham so Min/Max vao Mailbox va gui lenh CMD_DONE (0x0002).
        MCU se tu luu vao Data EEPROM, xac thuc Checksum va phan hoi ket qua.
        """
        if not self.is_connected:
            return False, "Not connected to device!", None

        try:
            # 1. Ghi 4 gia tri Min/Max va gui lenh DONE 0x0002
            self._send_tcl('capture "halt; wait_halt 100"')
            try:
                self._send_tcl(f"mwh 0x0094 {min1}")
                self._send_tcl(f"mwh 0x0096 {max1}")
                self._send_tcl(f"mwh 0x0098 {min2}")
                self._send_tcl(f"mwh 0x009A {max2}")
                self._send_tcl("mwh 0x0090 0x0002")
            finally:
                try:
                    self._send_tcl('capture "resume"')
                except Exception:
                    pass

            # 2. Doi MCU ghi Data EEPROM va readback verify (150ms)
            time.sleep(0.18)

            # 3. Doc lai trang thai phan hoi
            snap = self.read_snapshot()
            if not snap:
                return False, "No response from MCU after writing parameters!", None

            if snap.status == STATUS_PARAM_OK:
                self._target_in_setup = False
                return True, "SAVE SUCCESSFUL! Saved to internal EEPROM (0x4000) and applied.", snap
            else:
                return False, f"SAVE FAILED! MCU reported error (STATUS = {hex(snap.status)}).", snap
        except Exception as e:
            return False, f"Error saving calibration: {e}", None

    def exit_setup(self) -> Tuple[bool, str, Optional[DeviceSnapshot]]:
        """
        Thoát chế độ SETUP và đưa MCU trở lại hoạt động bình thường.
        """
        if not self.is_connected:
            return False, "Not connected!", None

        try:
            # Gui lenh DONE voi cac thong so dang co de MCU tro lai RUN
            snap = self.read_snapshot()
            if not snap:
                return False, "Connection to MCU lost!", None

            # Neu dang o SETUP, gui DONE de MCU thoat ve RUN
            self._send_tcl('capture "halt"')
            self._send_tcl("mwh 0x0090 0x0002")
            self._send_tcl('capture "resume"')
            time.sleep(0.1)

            updated = self.read_snapshot()
            self._target_in_setup = False
            return True, "Exited SETUP mode safely.", updated
        except Exception as e:
            return False, f"Error exiting SETUP: {e}", None

    def disconnect(self):
        """Dong ket noi OpenOCD va giai phong tat ca tai nguyen"""
        self._is_connected = False
        self._target_in_setup = False

        if self.sock:
            try:
                self._send_tcl('capture "resume"')
                self._send_tcl("shutdown")
            except Exception:
                pass
            try:
                self.sock.close()
            except Exception:
                pass
            self.sock = None

        if self.proc:
            try:
                self.proc.terminate()
                self.proc.wait(timeout=1.0)
            except Exception:
                try:
                    self.proc.kill()
                except Exception:
                    pass
            self.proc = None

        if self._log_file:
            try:
                self._log_file.close()
            except Exception:
                pass
            self._log_file = None
