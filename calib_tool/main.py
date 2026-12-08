from calib_tool.ui.main_window import CalibApp


def main() -> None:
    app = CalibApp()
    try:
        import pyi_splash
        pyi_splash.close()
    except ImportError:
        pass
    app.mainloop()


if __name__ == "__main__":
    main()
