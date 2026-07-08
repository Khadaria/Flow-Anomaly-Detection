from PySide6.QtWidgets import (QWidget, QVBoxLayout, QGroupBox, QScrollArea,
                                 QLabel, QDoubleSpinBox, QSpinBox, QComboBox,
                                 QFormLayout, QPushButton, QHBoxLayout, QFrame)
from PySide6.QtCore import Qt
from PySide6.QtGui import QFont

from .widgets import CollapsibleSection, ScientificInput
from .icons import get_icon

import copy

# Define hyperparameters for each algorithm
PARAM_DEFS_FLOW = {
    1: [("Threshold", "double", 7281912.91, 0.0, 1e12, "Distance limit for anomaly classification.")],
    2: [("Threshold", "double", 10032803.8, 0.0, 1e12, "Distance limit based on L1 norm.")],
    3: [("Threshold", "double", 1.58, 0.0, 1000000.0, "Mahalanobis distance cutoff."),
        ("Epsilon", "double", 1e-6, 1e-9, 1.0, "Constant added to covariance diagonal.")],
    4: [("Threshold", "double", 0.5, 0.0, 1000000.0, "Deviation limit from predicted value."),
        ("Alpha", "double", 0.1, 0.0, 1.0, "Data smoothing factor."),
        ("Beta", "double", 0.1, 0.0, 1.0, "Trend smoothing factor."),
        ("Signal", "combo", 0, ["Byte Rate", "Packet Rate"], "Signal index to monitor.")],
    5: [("Threshold", "double", 0.367, 0.0, 1.0, "Score threshold for classification."),
        ("Trees", "int", 100, 1, 1000, "Number of isolation trees."),
        ("Subsample", "int", 256, 16, 4096, "Samples used to build each tree.")],
    6: [("Max Rows", "int", 100000, 1000, 500000, "Maximum rows to process."),
        ("Percentile", "int", 95, 50, 99, "Percentile for threshold.")],
    7: [("Trees", "int", 50, 1, 1000, "Number of random cut trees."),
        ("Threshold", "double", 10.0, 0.0, 1000000.0, "Anomaly score threshold."),
        ("Anomaly Window", "int", 5, 1, 100, "Recent anomalies needed for detection.")],
    8: [("Min Instances", "int", 30, 1, 1000, "Burn-in period."),
        ("Threshold", "double", 50.0, 0.0, 100000.0, "Lambda threshold to trigger detection."),
        ("Alpha", "double", 0.99, 0.0, 1.0, "Decay factor for running mean."),
        ("Delta", "double", 0.005, 0.0, 1.0, "Tolerable drift change limit.")],
    10: [("Delta", "double", 0.001, 0.0001, 1.0, "Confidence limit."),
         ("Threshold", "double", 0.5, 0.0, 10.0, "Score limit.")],
    11: [("Threshold", "double", 5.0, 0.0, 1e12, "Cumulative deviation cutoff."),
        ("Drift", "double", 0.05, 0.001, 100.0, "Allowed drift parameter.")],
    12: [("K", "int", 2, 2, 50, "Number of clusters."),
        ("Warmup", "int", 200, 10, 10000, "Rows used for initial clustering."),
        ("Threshold", "double", 2832642.81, 0.0, 1e12, "Distance from nearest centroid.")],
    13: [("K", "int", 100, 10, 10000, "Reservoir capacity."),
        ("Threshold", "double", 1.05, 0.0, 1e12, "Anomaly score cutoff.")],
    14: [("Width", "int", 2000, 100, 100000, "Number of hash buckets."),
         ("Depth", "int", 5, 1, 50, "Number of independent hash functions."),
         ("Threshold", "double", 0.01, 0.001, 1.0, "Frequency cutoff.")],
    15: [("Alpha", "double", 0.05, 0.0, 1.0, "Weighting factor for recent observations."),
         ("Z-score Threshold", "double", 1.5, 0.0, 20.0, "Standard deviation multiplier.")]
}

PARAM_DEFS_TS = copy.deepcopy(PARAM_DEFS_FLOW)
PARAM_DEFS_TS[1][0] = ("Threshold", "double", 714733.9375, 0.0, 1e12, "Distance limit for anomaly classification.")
PARAM_DEFS_TS[2][0] = ("Threshold", "double", 1420830.83, 0.0, 1e12, "Distance limit based on L1 norm.")
PARAM_DEFS_TS[3][0] = ("Threshold", "double", 2.04, 0.0, 1000000.0, "Mahalanobis distance cutoff.")
PARAM_DEFS_TS[4][0] = ("Threshold", "double", 9503.88, 0.0, 1000000.0, "Deviation limit from predicted value.")
PARAM_DEFS_TS[5][0] = ("Threshold", "double", 0.4957, 0.0, 1.0, "Score threshold for classification.")
PARAM_DEFS_TS[12][2] = ("Threshold", "double", 670609.0625, 0.0, 1e12, "Distance from nearest centroid.")
PARAM_DEFS_TS[13][1] = ("Threshold", "double", 1.47, 0.0, 1e12, "Anomaly score cutoff.")

PARAM_DEFS = {
    1: PARAM_DEFS_FLOW,
    2: PARAM_DEFS_TS
}

import csv
import os

def load_optuna_defaults():
    filepath = "optuna_best_hyperparams.csv"
    if not os.path.exists(filepath):
        filepath = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "optuna_best_hyperparams.csv")
        if not os.path.exists(filepath):
            return
            
    algo_names = {
        "Euclidean": 1, "Manhattan": 2, "Mahalanobis": 3, "Holt-Winters": 4,
        "Isolation Forest": 5, "COPOD": 6, "RRCF": 7, "Page-Hinkley": 8,
        "Bloom Filter": 9, "ADWIN": 10, "CUSUM": 11, "K-Means": 12,
        "Reservoir Sampling": 13, "Count-Min Sketch": 14, "EWMA": 15
    }
    
    try:
        with open(filepath, "r") as f:
            reader = csv.DictReader(f)
            for row in reader:
                algo_name = row["Algorithm"]
                if algo_name not in algo_names:
                    continue
                algo_id = algo_names[algo_name]
                ds = 1 if row["Dataset"] == "Flow" else 2
                
                hyper_str = row["Best_Hyperparams"]
                if not hyper_str or hyper_str == "None":
                    continue
                    
                defs = PARAM_DEFS_FLOW if ds == 1 else PARAM_DEFS_TS
                if algo_id not in defs:
                    continue
                    
                pairs = hyper_str.split(" | ")
                optuna_params = {}
                for pair in pairs:
                    k, v = pair.split("=")
                    try:
                        optuna_params[k] = float(v) if ("." in v or "e" in v.lower()) else int(v)
                    except ValueError:
                        optuna_params[k] = v
                        
                for i, p_def in enumerate(defs[algo_id]):
                    name = p_def[0]
                    if name in optuna_params:
                        new_def = list(p_def)
                        new_def[2] = optuna_params[name]
                        defs[algo_id][i] = tuple(new_def)
    except Exception as e:
        print(f"Failed to load optuna defaults: {e}")

load_optuna_defaults()

class HyperparameterPanel(QWidget):
    def __init__(self, parent=None):
        super().__init__(parent)
        self.layout = QVBoxLayout(self)
        self.layout.setContentsMargins(0, 0, 0, 0)
        self.layout.setSpacing(0)

        self.current_dataset_id = 1
        self.selected_algos = []

        self.section = CollapsibleSection(
            "Hyperparameters", icon_name="sliders", icon_color="#f59e0b"
        )

        self.scroll_area = QScrollArea()
        self.scroll_area.setWidgetResizable(True)
        self.scroll_area.setMinimumHeight(150)
        self.scroll_widget = QWidget()
        self.scroll_layout = QVBoxLayout(self.scroll_widget)
        self.scroll_layout.setSpacing(8)
        self.scroll_area.setWidget(self.scroll_widget)

        self.section.add_widget(self.scroll_area)
        self.layout.addWidget(self.section)

        self.current_widgets = {} # map algo_id -> dict of param_name -> widget
        self._default_values = {} # map algo_id -> dict of param_name -> default_value

    def set_dataset_context(self, dataset_id):
        if self.current_dataset_id != dataset_id:
            self.current_dataset_id = dataset_id
            self.update_algorithms(self.selected_algos)

    def update_algorithms(self, algorithms):
        self.selected_algos = algorithms
        # Clear layout
        for i in reversed(range(self.scroll_layout.count())):
            widget = self.scroll_layout.itemAt(i).widget()
            if widget:
                widget.setParent(None)

        self.current_widgets.clear()
        self._default_values.clear()

        for algo in algorithms:
            algo_id = algo["id"]
            current_defs = PARAM_DEFS.get(self.current_dataset_id, PARAM_DEFS_FLOW)
            if algo_id not in current_defs:
                continue

            # Create a card-style frame for each algorithm
            card = QFrame()
            card.setObjectName("metricCard")
            card_layout = QVBoxLayout(card)
            card_layout.setContentsMargins(10, 10, 10, 10)
            card_layout.setSpacing(6)

            # Header with algorithm name + reset button
            header = QHBoxLayout()
            header.setContentsMargins(0, 0, 0, 4)
            
            icon_label = QLabel()
            icon_label.setPixmap(get_icon("sliders", "#a78bfa").pixmap(16, 16))
            header.addWidget(icon_label)
            
            name_label = QLabel(algo['name'])
            name_label.setFont(QFont("Segoe UI", 11, QFont.Bold))
            name_label.setStyleSheet("color: #a78bfa; background: transparent;")
            header.addWidget(name_label)
            header.addStretch()

            reset_btn = QPushButton()
            reset_btn.setIcon(get_icon("refresh", "#a0aec0"))
            reset_btn.setToolTip("Reset to defaults")
            reset_btn.setFixedSize(26, 26)
            reset_btn.setCursor(Qt.PointingHandCursor)
            reset_btn.setStyleSheet("QPushButton { border: none; border-radius: 4px; padding: 3px; } QPushButton:hover { background-color: rgba(124,58,237,0.15); }")
            header.addWidget(reset_btn)

            card_layout.addLayout(header)

            # Inner frame for parameters form to give it a distinct look
            inner_frame = QFrame()
            inner_frame.setObjectName("innerForm")
            inner_frame.setStyleSheet("QFrame#innerForm { background-color: rgba(0, 0, 0, 0.1); border-radius: 6px; padding: 4px; }")
            form_layout_wrapper = QVBoxLayout(inner_frame)
            form_layout_wrapper.setContentsMargins(4, 4, 4, 4)

            form = QFormLayout()
            form.setSpacing(10)
            form.setContentsMargins(0, 0, 0, 0)
            self.current_widgets[algo_id] = {}
            self._default_values[algo_id] = {}

            current_defs = PARAM_DEFS.get(self.current_dataset_id, PARAM_DEFS_FLOW)
            for param in current_defs[algo_id]:
                name, ptype = param[0], param[1]
                tooltip = param[-1]

                def fmt(v):
                    if isinstance(v, (int, float)) and v >= 100000:
                        return f"{v:.0e}".replace("+", "").replace("e0", "e")
                    return str(v)

                # Build label with range info
                if ptype == "double":
                    range_text = f"{fmt(param[3])} – {fmt(param[4])}"
                    default_val = param[2]
                elif ptype == "int":
                    range_text = f"{fmt(param[3])} – {fmt(param[4])}"
                    default_val = param[2]
                else:
                    range_text = ""
                    default_val = param[2]

                label_layout = QVBoxLayout()
                label_layout.setSpacing(1)
                name_lbl = QLabel(name)
                name_lbl.setFont(QFont("Segoe UI", 9, QFont.DemiBold))
                name_lbl.setToolTip(tooltip)
                name_lbl.setStyleSheet("background: transparent;")
                label_layout.addWidget(name_lbl)

                if range_text:
                    range_lbl = QLabel(f"Range: {range_text}")
                    range_lbl.setObjectName("mutedLabel")
                    range_lbl.setFont(QFont("Segoe UI", 8))
                    range_lbl.setStyleSheet("color: #94a3b8; background: transparent;")
                    label_layout.addWidget(range_lbl)

                label_widget = QWidget()
                label_widget.setLayout(label_layout)

                if ptype == "double":
                    w = ScientificInput(is_int=False)
                    w.setRange(param[3], param[4])
                    w.setValue(param[2])
                    w.setDecimals(4)
                    w.setToolTip(tooltip)
                    w.setMinimumHeight(28)
                elif ptype == "int":
                    w = ScientificInput(is_int=True)
                    w.setRange(param[3], param[4])
                    w.setValue(param[2])
                    w.setToolTip(tooltip)
                    w.setMinimumHeight(28)
                elif ptype == "combo":
                    w = QComboBox()
                    w.addItems(param[3])
                    w.setCurrentIndex(param[2])
                    w.setToolTip(tooltip)
                    w.setMinimumHeight(28)
                    w.setMaximumWidth(120)

                form.addRow(label_widget, w)
                self.current_widgets[algo_id][name] = w
                self._default_values[algo_id][name] = default_val

            form_layout_wrapper.addLayout(form)
            card_layout.addWidget(inner_frame)

            # Connect reset button
            reset_btn.clicked.connect(lambda checked, aid=algo_id: self._reset_to_defaults(aid))

            self.scroll_layout.addWidget(card)

        self.scroll_layout.addStretch()

    def _reset_to_defaults(self, algo_id):
        """Reset parameters for a specific algorithm to their defaults."""
        if algo_id not in self.current_widgets:
            return
        if algo_id not in self._default_values:
            return
        for name, w in self.current_widgets[algo_id].items():
            default = self._default_values[algo_id].get(name)
            if default is not None:
                if isinstance(w, QComboBox):
                    w.setCurrentIndex(default)
                else:
                    w.setValue(default)

    def get_hyperparameters(self):
        config = {}
        for algo_id, widgets in self.current_widgets.items():
            config[algo_id] = {}
            for name, w in widgets.items():
                if isinstance(w, QComboBox):
                    config[algo_id][name] = w.currentIndex()
                else:
                    config[algo_id][name] = w.value()
        return config

    def set_hyperparameters(self, config):
        for algo_id_str, params in config.items():
            algo_id = int(algo_id_str)
            if algo_id in self.current_widgets:
                for name, value in params.items():
                    if name in self.current_widgets[algo_id]:
                        w = self.current_widgets[algo_id][name]
                        if isinstance(w, QComboBox):
                            w.setCurrentIndex(value)
                        else:
                            w.setValue(value)
