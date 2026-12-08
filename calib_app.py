try:
    import pyi_splash
    pyi_splash.update_text("Starting Zomboni Calibration Tool...")
except ImportError:
    pass

from calib_tool.main import main

if __name__ == "__main__":
    main()
