"""Kiem thu controller + GUI voi driver gia lap (khong can phan cung).
Chay: python -m tests.test_controller
"""
import queue
import time

from calib_tool.core.controller import (
    ST_DISCONNECTED,
    ST_SETUP,
    CalibController,
)
from calib_tool.core.models import (
    STATUS_IN_SETUP,
    STATUS_PARAM_ERR,
    STATUS_PARAM_OK,
    DeviceSnapshot,
)


class FakeDriver:
    scenario = {}

    def __init__(self):
        sc = FakeDriver.scenario
        self.sc = sc
        self.connected = False
        self.reads = 0
        self.saved = None
        self.resumed = False

    is_connected = property(lambda self: self.connected)

    def _snap(self, status=STATUS_IN_SETUP):
        return DeviceSnapshot(status=status, live1=500 + self.reads, live2=300, min1=0, max1=1020, min2=0, max2=1020)

    def connect(self):
        if self.sc.get("connect_fail"):
            return False, "Không tìm thấy ST-Link V2!", None
        self.connected = True
        return True, "ok", self._snap(0)

    def enter_setup(self):
        if self.sc.get("setup_fail"):
            return False, "no setup", None
        return True, "setup", self._snap()

    def read_snapshot(self):
        self.reads += 1
        if self.sc.get("lose_after") is not None and self.reads > self.sc["lose_after"]:
            self.connected = False
            return None
        return self._snap()

    def save_calibration(self, a, b, c, d):
        self.saved = (a, b, c, d)
        if self.sc.get("save_err"):
            return False, "err", self._snap(STATUS_PARAM_ERR)
        if self.sc.get("save_slow"):
            return False, "slow", self._snap(STATUS_IN_SETUP)
        return True, "saved", self._snap(STATUS_PARAM_OK)

    def exit_setup(self):
        return True, "exit", self._snap(0)

    def disconnect(self):
        self.connected = False


def drain(c, timeout=3.0, until=None):
    evs, end = [], time.time() + timeout
    while time.time() < end:
        try:
            e = c.events.get(timeout=0.05)
            evs.append(e)
            if until and until(e):
                break
        except queue.Empty:
            pass
    return evs


def mk(**sc):
    FakeDriver.scenario = sc
    return CalibController(driver_factory=FakeDriver, poll_interval=0.02)


def test_connect_fail():
    c = mk(connect_fail=True)
    c.submit("connect")
    evs = drain(c, until=lambda e: e[0] == "error")
    assert any(e[0] == "error" for e in evs) and c.state == ST_DISCONNECTED
    c.shutdown()


def test_setup_fail_not_connected():
    c = mk(setup_fail=True)
    c.submit("connect")
    drain(c, until=lambda e: e[0] == "error")
    assert c.state == ST_DISCONNECTED
    c.shutdown()


def test_connect_poll_save_ok():
    c = mk()
    c.submit("connect")
    evs = drain(c, 1.0)
    assert c.state == ST_SETUP
    assert sum(1 for e in evs if e[0] == "snapshot") >= 3  # realtime
    c.submit("save", 100, 900, 50, 800)
    evs = drain(c, until=lambda e: e[0] == "saved")
    assert any(e[0] == "saved" for e in evs) and c.state == ST_DISCONNECTED
    c.shutdown()


def test_save_invalid_not_sent():
    c = mk()
    c.submit("connect")
    drain(c, 0.3)
    c.submit("save", 900, 100, 0, 1020)
    evs = drain(c, until=lambda e: e[0] == "error")
    assert any(e[0] == "error" for e in evs) and c.state == ST_SETUP
    c.submit("save", 0, 2000, 0, 1020)
    evs = drain(c, until=lambda e: e[0] == "error")
    assert any(e[0] == "error" for e in evs) and c.state == ST_SETUP
    c.shutdown()


def test_save_eeprom_error_stays_setup():
    c = mk(save_err=True)
    c.submit("connect")
    drain(c, 0.3)
    c.submit("save", 100, 900, 50, 800)
    evs = drain(c, until=lambda e: e[0] == "error")
    assert any(e[0] == "error" for e in evs)
    drain(c, 0.2)
    assert c.state == ST_SETUP  # dong co van bi khoa, co the thu lai
    c.shutdown()


def test_save_slow_mcu_not_ack():
    c = mk(save_slow=True)
    c.submit("connect")
    drain(c, 0.3)
    c.submit("save", 100, 900, 50, 800)
    evs = drain(c, 3.0, until=lambda e: e[0] == "error")
    assert any(e[0] == "error" for e in evs) and c.state == ST_SETUP
    c.shutdown()


def test_connection_lost():
    c = mk(lose_after=3)
    c.submit("connect")
    evs = drain(c, 3.5, until=lambda e: e[0] == "error")
    assert any(e[0] == "error" and e[1] == "Connection Lost" for e in evs)
    assert c.state == ST_DISCONNECTED
    c.shutdown()


def test_gui_smoke():
    from calib_tool.ui.main_window import CalibApp

    c = mk()
    app = CalibApp(controller=c)
    app.update()
    assert str(app.connect_btn.cget("state")) == "normal"
    assert str(app.save_btn.cget("state")) == "disabled"
    app._on_connect()
    end = time.time() + 3
    while time.time() < end and app.app_state != ST_SETUP:
        app.update()
        time.sleep(0.02)
    assert app.app_state == ST_SETUP
    for _ in range(10):
        app.update()
        time.sleep(0.03)
    assert app.ch1.has_live
    app._on_set(app.ch1, "min")
    assert app.ch1.min_var.get() == str(app.ch1.live)
    app._on_set(app.ch2, "max")
    assert app.ch2.max_var.get() == str(app.ch2.live)
    assert str(app.save_btn.cget("state")) == "normal"
    app.ctrl.shutdown()
    app.destroy()


def test_exit_setup_flow():
    c = mk()
    c.submit("connect")
    drain(c, 0.3)
    assert c.state == ST_SETUP
    c.submit("exit_setup")
    drain(c, until=lambda e: e[0] == "state" and e[1] == ST_DISCONNECTED)
    assert c.state == ST_DISCONNECTED
    c.shutdown()


def test_gui_save_button_reenabled_on_error():
    from unittest.mock import patch
    from calib_tool.ui.main_window import CalibApp

    c = mk()
    app = CalibApp(controller=c)
    app.update()
    app._on_connect()
    end = time.time() + 2
    while time.time() < end and app.app_state != ST_SETUP:
        app.update()
        time.sleep(0.02)
    assert app.app_state == ST_SETUP
    assert str(app.save_btn.cget("state")) == "normal"

    # Nhap gia tri Min > Max sai quy dinh
    app.ch1.min_var.set("800")
    app.ch1.max_var.set("200")
    app.ch2.min_var.set("0")
    app.ch2.max_var.set("1020")

    # Mock messagebox.showerror de khong bi chan boi modal popup
    with patch("tkinter.messagebox.showerror"):
        app._on_save()
        assert str(app.save_btn.cget("state")) == "disabled"
        end = time.time() + 2
        while time.time() < end and str(app.save_btn.cget("state")) == "disabled":
            app.update()
            time.sleep(0.02)
        # Nut Save bat buoc phai duoc mo lai sau khi bao loi
        assert str(app.save_btn.cget("state")) == "normal"

    app.ctrl.shutdown()
    app.destroy()


def test_gui_pwm_duty_calculation():
    from calib_tool.ui.main_window import CalibApp

    c = mk()
    app = CalibApp(controller=c)
    app.update()

    # Kiem tra tinh toan Duty PWM tren panel
    app.ch1.min_var.set("200")
    app.ch1.max_var.set("800")
    app.ch1.update_live(500)
    assert "PWM: 50%" in app.ch1.sub_label.cget("text")
    assert "1.61 V" in app.ch1.sub_label.cget("text") or "1.62 V" in app.ch1.sub_label.cget("text")

    app.ch1.update_live(100)
    assert "PWM: 0%" in app.ch1.sub_label.cget("text")

    app.ch1.update_live(900)
    assert "PWM: 100%" in app.ch1.sub_label.cget("text")

    app.ctrl.shutdown()
    app.destroy()


if __name__ == "__main__":
    for name, fn in list(globals().items()):
        if name.startswith("test_"):
            fn()
            print("PASS", name)

