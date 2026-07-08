import sys
from PySide6.QtWidgets import QApplication
from PySide6.QtGui import QFont
from .main_window import MainWindow
from .theme import get_palette

def run_app():
    app = QApplication(sys.argv)

    # Set global application style
    app.setStyle("Fusion")

    # Apply dark palette as default
    app.setPalette(get_palette("dark"))

    # Set application-wide font
    font = QFont("Segoe UI", 10)
    font.setHintingPreference(QFont.PreferFullHinting)
    app.setFont(font)

    window = MainWindow(theme="dark")
    window.show()

    sys.exit(app.exec())

if __name__ == "__main__":
    run_app()
