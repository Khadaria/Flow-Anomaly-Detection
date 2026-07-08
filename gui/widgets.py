"""
Reusable custom widgets for the Flow Anomaly Detection Dashboard.
"""

from PySide6.QtWidgets import (
    QWidget, QVBoxLayout, QHBoxLayout, QLabel, QFrame,
    QPushButton, QSizePolicy, QGraphicsOpacityEffect, QLineEdit,
    QProgressBar, QApplication
)
from PySide6.QtCore import (
    Qt, QPropertyAnimation, QEasingCurve, QTimer, Property, QSize
)
from PySide6.QtGui import QFont, QColor, QDoubleValidator, QIntValidator

from .icons import get_icon, get_pixmap


# ---------------------------------------------------------------------------
# CollapsibleSection
# ---------------------------------------------------------------------------

class CollapsibleSection(QWidget):
    """
    A collapsible panel with a clickable header that shows/hides its content.
    """

    def __init__(self, title: str, icon_name: str = "", parent=None,
                 icon_color: str = "#a78bfa", initially_expanded: bool = True):
        super().__init__(parent)
        self._is_expanded = initially_expanded
        self._icon_name = icon_name
        self._icon_color = icon_color
        self._title = title

        self._main_layout = QVBoxLayout(self)
        self._main_layout.setContentsMargins(0, 0, 0, 0)
        self._main_layout.setSpacing(0)

        # --- Header button ---
        self._header = QPushButton()
        self._header.setCheckable(True)
        self._header.setChecked(initially_expanded)
        self._header.setCursor(Qt.PointingHandCursor)
        self._header.setFixedHeight(36)
        self._header.clicked.connect(self._toggle)
        self._update_header_text()
        self._header.setStyleSheet("""
            QPushButton {
                background-color: transparent;
                border: none;
                border-bottom: 1px solid palette(mid);
                text-align: left;
                padding: 6px 10px;
                font-weight: bold;
                font-size: 10pt;
            }
            QPushButton:hover {
                background-color: rgba(124, 58, 237, 0.08);
            }
        """)

        self._main_layout.addWidget(self._header)

        # --- Content container ---
        self._content = QWidget()
        self._content_layout = QVBoxLayout(self._content)
        self._content_layout.setContentsMargins(4, 6, 4, 6)
        self._content_layout.setSpacing(4)
        self._main_layout.addWidget(self._content)

        if not initially_expanded:
            self._content.setMaximumHeight(0)
            self._content.setVisible(False)

    def _update_header_text(self):
        arrow = "▾" if self._is_expanded else "▸"
        prefix = ""
        if self._icon_name:
            prefix = "  "  # space for icon set via setIcon below
        self._header.setText(f"  {arrow}  {self._title}")
        if self._icon_name:
            self._header.setIcon(get_icon(self._icon_name, self._icon_color))

    def _toggle(self):
        self._is_expanded = not self._is_expanded
        self._update_header_text()

        if self._is_expanded:
            self._content.setVisible(True)
            self._content.setMaximumHeight(16777215)  # QWIDGETSIZE_MAX
        else:
            self._content.setMaximumHeight(0)
            self._content.setVisible(False)

    def content_layout(self) -> QVBoxLayout:
        """Return the layout where child widgets should be added."""
        return self._content_layout

    def add_widget(self, widget):
        """Convenience: add a widget to the content area."""
        self._content_layout.addWidget(widget)

    def add_layout(self, layout):
        """Convenience: add a layout to the content area."""
        self._content_layout.addLayout(layout)

    def set_expanded(self, expanded: bool):
        if expanded != self._is_expanded:
            self._toggle()


# ---------------------------------------------------------------------------
# MetricCard
# ---------------------------------------------------------------------------

class MetricCard(QFrame):
    """
    A rounded card displaying a metric with icon, label, value, and optional delta.
    """

    def __init__(self, label: str = "", value: str = "—", icon_name: str = "chart",
                 color: str = "#7c3aed", parent=None):
        super().__init__(parent)
        self.setObjectName("metricCard")
        self.setFrameShape(QFrame.NoFrame)
        self.setMinimumWidth(150)
        self.setMinimumHeight(80)

        layout = QVBoxLayout(self)
        layout.setContentsMargins(14, 10, 14, 10)
        layout.setSpacing(4)

        # Top row: icon + label
        top_row = QHBoxLayout()
        top_row.setSpacing(6)

        self._icon_label = QLabel()
        self._icon_label.setPixmap(get_pixmap(icon_name, color, 18))
        self._icon_label.setFixedSize(18, 18)
        top_row.addWidget(self._icon_label)

        self._label = QLabel(label)
        self._label.setObjectName("mutedLabel")
        self._label.setFont(QFont("Segoe UI", 9))
        top_row.addWidget(self._label)
        top_row.addStretch()

        layout.addLayout(top_row)

        # Value
        self._value_label = QLabel(value)
        self._value_label.setFont(QFont("Segoe UI", 18, QFont.Bold))
        self._value_label.setStyleSheet(f"color: {color};")
        layout.addWidget(self._value_label)

        # Delta (optional)
        self._delta_label = QLabel("")
        self._delta_label.setFont(QFont("Segoe UI", 8))
        self._delta_label.setVisible(False)
        layout.addWidget(self._delta_label)

        self._color = color

    def set_value(self, value: str, delta: str = "", delta_positive: bool = True):
        # Use a uniform font size to keep cards visually balanced
        font_size = "12pt" if len(value) > 12 else "14pt"
        self._value_label.setText(value)
        self._value_label.setStyleSheet(f"color: {self._color}; font-size: {font_size}; font-weight: bold;")
        if delta:
            self._delta_label.setText(delta)
            dc = "#10b981" if delta_positive else "#ef4444"
            self._delta_label.setStyleSheet(f"color: {dc}; font-size: 8pt;")
            self._delta_label.setVisible(True)
        else:
            self._delta_label.setVisible(False)

    def set_color(self, color: str):
        self._color = color
        value = self._value_label.text()
        font_size = "12pt" if len(value) > 12 else "14pt"
        self._value_label.setStyleSheet(f"color: {color}; font-size: {font_size}; font-weight: bold;")

    def set_icon(self, icon_name: str, color: str = ""):
        c = color or self._color
        self._icon_label.setPixmap(get_pixmap(icon_name, c, 18))


# ---------------------------------------------------------------------------
# StatusIndicator
# ---------------------------------------------------------------------------

class StatusIndicator(QWidget):
    """A small colored dot + text label indicating status."""

    STATUS_COLORS = {
        "ready":    "#10b981",
        "running":  "#3b82f6",
        "error":    "#ef4444",
        "finished": "#10b981",
        "stopped":  "#f59e0b",
    }

    def __init__(self, text: str = "Ready", status: str = "ready", parent=None):
        super().__init__(parent)
        layout = QHBoxLayout(self)
        layout.setContentsMargins(4, 0, 4, 0)
        layout.setSpacing(6)

        self._dot = QLabel("●")
        self._dot.setFont(QFont("Segoe UI", 8))
        self._text_label = QLabel(text)
        self._text_label.setFont(QFont("Segoe UI", 9))

        layout.addWidget(self._dot)
        layout.addWidget(self._text_label)

        self.set_status(status, text)

    def set_status(self, status: str, text: str = ""):
        color = self.STATUS_COLORS.get(status, "#a0aec0")
        self._dot.setStyleSheet(f"color: {color}; background: transparent;")
        if text:
            self._text_label.setText(text)
        self._text_label.setStyleSheet("background: transparent;")


# ---------------------------------------------------------------------------
# ToastNotification
# ---------------------------------------------------------------------------

class ToastNotification(QFrame):
    """
    A slide-in notification that auto-dismisses.
    Call ToastNotification.show_toast(parent, message, toast_type) to use.
    """

    TYPE_STYLES = {
        "success": ("#10b981", "#d1fae5", "check-circle"),
        "error":   ("#ef4444", "#fee2e2", "x-circle"),
        "warning": ("#f59e0b", "#fef3c7", "warning"),
        "info":    ("#3b82f6", "#dbeafe", "info"),
    }

    def __init__(self, message: str, toast_type: str = "info", parent=None):
        super().__init__(parent)
        self.setWindowFlags(Qt.FramelessWindowHint | Qt.Tool | Qt.WindowStaysOnTopHint)
        self.setAttribute(Qt.WA_TranslucentBackground)
        self.setFixedHeight(50)
        self.setMinimumWidth(300)

        color, bg, icon_name = self.TYPE_STYLES.get(toast_type, self.TYPE_STYLES["info"])

        self.setStyleSheet(f"""
            QFrame {{
                background-color: {bg};
                border: 1px solid {color};
                border-radius: 8px;
                padding: 8px 14px;
            }}
        """)

        layout = QHBoxLayout(self)
        layout.setContentsMargins(12, 6, 12, 6)
        layout.setSpacing(10)

        icon_label = QLabel()
        icon_label.setPixmap(get_pixmap(icon_name, color, 20))
        icon_label.setFixedSize(20, 20)
        icon_label.setStyleSheet("background: transparent; border: none;")
        layout.addWidget(icon_label)

        text_label = QLabel(message)
        text_label.setStyleSheet(f"color: {color}; font-weight: 600; font-size: 10pt; background: transparent; border: none;")
        layout.addWidget(text_label)
        layout.addStretch()

        # Auto dismiss
        QTimer.singleShot(3000, self.close)

    @staticmethod
    def show_toast(parent, message: str, toast_type: str = "info"):
        toast = ToastNotification(message, toast_type)
        if parent:
            # Position at top-right of parent
            parent_geom = parent.geometry()
            x = parent_geom.x() + parent_geom.width() - toast.minimumWidth() - 20
            y = parent_geom.y() + 60
            toast.move(x, y)
        toast.show()
        return toast


# ---------------------------------------------------------------------------
# SearchBar
# ---------------------------------------------------------------------------

class SearchBar(QLineEdit):
    """A styled search input with placeholder and clear button."""

    def __init__(self, placeholder: str = "Search...", parent=None):
        super().__init__(parent)
        self.setPlaceholderText(f"  🔍  {placeholder}")
        self.setClearButtonEnabled(True)
        self.setFixedHeight(32)


# ---------------------------------------------------------------------------
# ModernProgressBar — just a styled QProgressBar
# ---------------------------------------------------------------------------

class ModernProgressBar(QProgressBar):
    """A styled progress bar with text overlay."""
    def __init__(self, parent=None):
        super().__init__(parent)
        self.setTextVisible(True)
        self.setFixedHeight(22)
        self.setFormat("%p%")
        self.setValue(0)

class ScientificInput(QLineEdit):
    """A narrow QLineEdit wrapper for floats/ints that supports scientific notation."""
    def __init__(self, is_int=False, parent=None):
        super().__init__(parent)
        self.is_int = is_int
        self.setMaximumWidth(120)

    def setValue(self, val):
        if self.is_int:
            self.setText(str(int(val)))
        else:
            if isinstance(val, (int, float)):
                if val == 0:
                    self.setText("0.0")
                elif val >= 100000 or val <= -100000 or (0 < abs(val) < 0.0001):
                    self.setText(f"{val:g}")
                else:
                    self.setText(str(val))
            else:
                self.setText(str(val))

    def value(self):
        txt = self.text().strip()
        try:
            return int(float(txt)) if self.is_int else float(txt)
        except ValueError:
            return 0 if self.is_int else 0.0

    def setRange(self, min_val, max_val):
        pass
    
    def setDecimals(self, decimals):
        pass
