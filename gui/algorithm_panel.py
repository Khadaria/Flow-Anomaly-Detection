from PySide6.QtWidgets import (QWidget, QVBoxLayout, QListWidget, QListWidgetItem,
                                 QAbstractItemView, QCheckBox, QHBoxLayout)
from PySide6.QtCore import Signal, Qt
from PySide6.QtGui import QFont

from .widgets import CollapsibleSection, SearchBar

ALGORITHMS = [
    (4, "Holt-Winters"), (5, "Isolation Forest"), (9, "Bloom Filter"),
    (8, "Page-Hinkley"), (13, "Reservoir Sampling"), (12, "K-Means"),
    (10, "ADWIN"), (11, "CUSUM"), (14, "Count-Min Sketch"),
    (15, "EWMA"), (1, "Euclidean"), (2, "Manhattan"),
    (3, "Mahalanobis"), (6, "COPOD"), (7, "RRCF")
]

class AlgorithmPanel(QWidget):
    selectionChanged = Signal(list)

    def __init__(self, parent=None):
        super().__init__(parent)
        self.layout = QVBoxLayout(self)
        self.layout.setContentsMargins(0, 0, 0, 0)
        self.layout.setSpacing(0)

        self.section = CollapsibleSection(
            "Algorithms", icon_name="algorithm", icon_color="#8b5cf6",
            initially_expanded=False
        )

        # Search bar
        self.search_bar = SearchBar("Filter algorithms...")
        self.search_bar.textChanged.connect(self._filter_algorithms)
        self.section.add_widget(self.search_bar)

        # Select All
        controls_row = QHBoxLayout()
        self.select_all_cb = QCheckBox("Select All")
        self.select_all_cb.setCursor(Qt.PointingHandCursor)
        self.select_all_cb.setFont(QFont("Segoe UI", 9))
        controls_row.addWidget(self.select_all_cb)
        controls_row.addStretch()
        self.section.add_layout(controls_row)

        # Algorithm list
        self.list_widget = QListWidget()
        self.list_widget.setSelectionMode(QAbstractItemView.MultiSelection)
        self.list_widget.setMinimumHeight(100)
        self.list_widget.setMaximumHeight(160)

        for algo_id, algo_name in ALGORITHMS:
            item = QListWidgetItem(f"  {algo_name}")
            item.setData(99, algo_id)  # Store ID in custom data role
            item.setToolTip(f"Algorithm #{algo_id}: {algo_name}")
            self.list_widget.addItem(item)

        self.list_widget.itemSelectionChanged.connect(self._on_selection_changed)
        self.select_all_cb.stateChanged.connect(self._on_select_all)

        self.section.add_widget(self.list_widget)

        # Count label
        self._count_label = QWidget()
        count_layout = QHBoxLayout(self._count_label)
        count_layout.setContentsMargins(4, 2, 4, 2)
        from PySide6.QtWidgets import QLabel
        self._count_text = QLabel("1 / 15 selected")
        self._count_text.setObjectName("mutedLabel")
        self._count_text.setFont(QFont("Segoe UI", 8))
        count_layout.addStretch()
        count_layout.addWidget(self._count_text)
        self.section.add_widget(self._count_label)

        # Select first by default
        self.list_widget.setCurrentRow(0)

        self.layout.addWidget(self.section)

    def _filter_algorithms(self, text):
        """Filter the list based on search text."""
        search = text.lower().strip()
        for i in range(self.list_widget.count()):
            item = self.list_widget.item(i)
            visible = search in item.text().lower() if search else True
            item.setHidden(not visible)

    def _on_select_all(self, state=None):
        is_checked = self.select_all_cb.isChecked()
        self.list_widget.blockSignals(True)
        for i in range(self.list_widget.count()):
            item = self.list_widget.item(i)
            if not item.isHidden():
                item.setSelected(is_checked)
        self.list_widget.blockSignals(False)
        self._on_selection_changed()

    def _on_selection_changed(self):
        selected = self.get_selected_algorithms()
        count = len(selected)
        total = self.list_widget.count()
        self._count_text.setText(f"{count} / {total} selected")
        self.selectionChanged.emit(selected)

    def get_selected_algorithms(self):
        selected = []
        for item in self.list_widget.selectedItems():
            algo_id = item.data(99)
            name = item.text().strip()
            selected.append({"id": algo_id, "name": name})
        return selected

    def set_selected_algorithms(self, algorithms):
        self.list_widget.clearSelection()
        algo_ids = [a["id"] for a in algorithms]
        for i in range(self.list_widget.count()):
            item = self.list_widget.item(i)
            if item.data(99) in algo_ids:
                item.setSelected(True)
