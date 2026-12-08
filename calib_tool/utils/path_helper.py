import os
import sys
from pathlib import Path
from typing import Optional


def get_base_dir() -> Path:
    """
    Tra ve thu muc goc cua ung dung:
    - Khi chay tu nguon (.py): thu muc cha cua calib_tool hoac calib_tool
    - Khi chay tu file dong goi PyInstaller (.exe): thu muc chua file .exe
    """
    if getattr(sys, "frozen", False):
        # Dang chay tu file .exe
        return Path(sys.executable).resolve().parent
    else:
        # Dang chay tu ma nguon python
        return Path(__file__).resolve().parent.parent.parent


def get_asset_path(filename: str) -> Optional[str]:
    """
    Tim duong dan tuyet doi den file tai nguyen (icon, image...)
    Ho tro ca che do chay script python va file .exe PyInstaller (onefile).
    """
    candidates = []
    if hasattr(sys, "_MEIPASS"):
        candidates.append(Path(sys._MEIPASS) / "calib_tool" / "assets" / filename)
        candidates.append(Path(sys._MEIPASS) / "assets" / filename)

    base_dir = get_base_dir()
    candidates.append(base_dir / "calib_tool" / "assets" / filename)
    candidates.append(Path(__file__).resolve().parent.parent / "assets" / filename)

    for cand in candidates:
        if cand.is_file():
            return str(cand)
    return None


def get_openocd_paths():
    """
    Tra ve (openocd_exe, scripts_dir) hop le.
    Kiem tra ca trong thu muc goc va thu muc cha.
    """
    base_dir = get_base_dir()
    
    # 1. Thu tim trong base_dir/tools/openocd/...
    candidates = [
        base_dir / "tools" / "openocd" / "xpack-openocd-0.12.0-7",
        base_dir.parent / "tools" / "openocd" / "xpack-openocd-0.12.0-7",
    ]
    
    # Neu chay tu MEIPASS (neu dong goi onefile)
    if hasattr(sys, "_MEIPASS"):
        candidates.insert(0, Path(sys._MEIPASS) / "tools" / "openocd" / "xpack-openocd-0.12.0-7")

    for cand in candidates:
        exe = cand / "bin" / "openocd.exe"
        scripts = cand / "openocd" / "scripts"
        if exe.is_file() and scripts.is_dir():
            return str(exe), str(scripts)

    # Neu khong tim thay trong thu muc con, tim truc tiep openocd tren PATH
    return "openocd.exe", ""
