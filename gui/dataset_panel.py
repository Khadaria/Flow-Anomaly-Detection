from PySide6.QtWidgets import QWidget, QVBoxLayout, QCheckBox, QLabel, QHBoxLayout, QFrame
from PySide6.QtCore import Qt, Signal
from PySide6.QtGui import QFont

from .widgets import CollapsibleSection
from .icons import get_pixmap


class DatasetPanel(QWidget):
    selection_changed = Signal()

    def __init__(self, parent=None):
        super().__init__(parent)
        self.layout = QVBoxLayout(self)
        self.layout.setContentsMargins(0, 0, 0, 0)
        self.layout.setSpacing(0)

        self.section = CollapsibleSection(
            "Datasets", icon_name="database", icon_color="#3b82f6"
        )

        # --- Flow Dataset ---
        self.flow_checkbox = QCheckBox()
        self.flow_checkbox.setChecked(True)
        flow_row = self._make_dataset_row(
            self.flow_checkbox,
            "Balanced Flow Dataset",
            "Network flow features with balanced normal/anomaly labels",
            "#3b82f6",
        )

        # --- Time-Series Dataset ---
        self.ts_checkbox = QCheckBox()
        ts_row = self._make_dataset_row(
            self.ts_checkbox,
            "Balanced Time-Series Dataset",
            "Temporal sequences with balanced normal/anomaly labels",
            "#8b5cf6",
        )

        self.section.add_widget(flow_row)
        self.section.add_widget(ts_row)

        self.layout.addWidget(self.section)

        self.flow_checkbox.stateChanged.connect(lambda state: self.selection_changed.emit())
        self.ts_checkbox.stateChanged.connect(lambda state: self.selection_changed.emit())

    # ---- helpers ----

    def _make_dataset_row(self, checkbox, title, description, color):
        """Create a styled row with checkbox, title and description."""
        frame = QFrame()
        frame.setStyleSheet(f"""
            QFrame {{
                background-color: transparent;
                border-radius: 6px;
                padding: 2px;
            }}
            QFrame:hover {{
                background-color: rgba(124, 58, 237, 0.06);
            }}
        """)
        row_layout = QHBoxLayout(frame)
        row_layout.setContentsMargins(6, 6, 6, 6)
        row_layout.setSpacing(10)

        checkbox.setCursor(Qt.PointingHandCursor)
        row_layout.addWidget(checkbox)

        text_layout = QVBoxLayout()
        text_layout.setSpacing(2)

        title_label = QLabel(title)
        title_label.setFont(QFont("Segoe UI", 10, QFont.DemiBold))
        title_label.setStyleSheet("background: transparent;")
        text_layout.addWidget(title_label)

        desc_label = QLabel(description)
        desc_label.setObjectName("mutedLabel")
        desc_label.setFont(QFont("Segoe UI", 8))
        desc_label.setWordWrap(True)
        desc_label.setStyleSheet("background: transparent;")
        text_layout.addWidget(desc_label)

        row_layout.addLayout(text_layout, 1)

        return frame

    # ---- public API (unchanged) ----

    def get_selected_datasets(self):
        datasets = []
        if self.flow_checkbox.isChecked():
            datasets.append({"id": 1, "name": "Flow Dataset"})
        if self.ts_checkbox.isChecked():
            datasets.append({"id": 2, "name": "Time-Series Dataset"})
        return datasets

    def set_selected_datasets(self, datasets):
        self.flow_checkbox.setChecked(False)
        self.ts_checkbox.setChecked(False)
        for ds in datasets:
            if ds["id"] == 1:
                self.flow_checkbox.setChecked(True)
            elif ds["id"] == 2:
                self.ts_checkbox.setChecked(True)
