from dataclasses import dataclass
from typing import Tuple

# Mailbox Protocol Constants
MAILBOX_ADDR = 0x0090
MAILBOX_WORD_COUNT = 8

CMD_NONE = 0x0000
CMD_ENTER_SETUP = 0x0001
CMD_DONE = 0x0002

STATUS_RUN_MODE = 0x0000
STATUS_IN_SETUP = 0x00AA
STATUS_PARAM_OK = 0x0001
STATUS_PARAM_ERR = 0x0002

ADC_MIN_LIMIT = 0
ADC_MAX_LIMIT = 1023
DEFAULT_MAX_TARGET = 1020


@dataclass
class DeviceSnapshot:
    cmd: int = CMD_NONE
    status: int = STATUS_RUN_MODE
    min1: int = 0
    max1: int = DEFAULT_MAX_TARGET
    min2: int = 0
    max2: int = DEFAULT_MAX_TARGET
    live1: int = 0
    live2: int = 0

    @property
    def is_in_setup(self) -> bool:
        return self.status == STATUS_IN_SETUP

    @property
    def is_run_mode(self) -> bool:
        return self.status == STATUS_RUN_MODE


def adc_to_voltage(adc_val: int) -> float:
    """Chuyen doi gia tri ADC 10-bit sang dien ap tuong ung (0.00V - 3.30V)"""
    v = (max(0, min(1023, adc_val)) * 3.3) / 1023.0
    return round(v, 2)


def adc_to_duty(adc_val: int, min_val: int, max_val: int) -> int:
    """Tinh phan tram duty cycle PWM (0% - 100%) dua tren dai Min/Max"""
    if min_val >= max_val or max_val == 0:
        return 0
    if adc_val <= min_val:
        return 0
    if adc_val >= max_val:
        return 100
    duty = ((adc_val - min_val) * 100) // (max_val - min_val)
    return max(0, min(100, int(duty)))


def validate_calibration(min1: int, max1: int, min2: int, max2: int) -> Tuple[bool, str]:
    """Validate all 4 Min/Max calibration parameters before sending to MCU"""
    for name, val in [("Fan Min", min1), ("Fan Max", max1), ("Wheel Min", min2), ("Wheel Max", max2)]:
        if not (ADC_MIN_LIMIT <= val <= ADC_MAX_LIMIT):
            return False, f"{name} ({val}) is out of allowed ADC range (0 - 1023)!"

    if min1 >= max1:
        return False, f"Fan Motor: Min ({min1}) must be less than Max ({max1})!"

    if min2 >= max2:
        return False, f"Wheel Motor: Min ({min2}) must be less than Max ({max2})!"

    if (max1 - min1) < 20:
        return False, f"Fan Motor: Control range is too narrow (Max - Min = {max1 - min1} < 20)!"

    if (max2 - min2) < 20:
        return False, f"Wheel Motor: Control range is too narrow (Max - Min = {max2 - min2} < 20)!"

    return True, "Valid configuration."
