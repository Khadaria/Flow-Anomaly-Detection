import pandas as pd
import os
from PySide6.QtWidgets import (QWidget, QVBoxLayout, QHBoxLayout, QTableView,
                                 QHeaderView, QScrollArea, QFrame,
                                 QLabel, QMenu, QApplication, QTabWidget, QPushButton)
from PySide6.QtCore import Qt, QAbstractTableModel
from PySide6.QtGui import QFont, QColor, QAction

from .widgets import MetricCard, SearchBar
from .icons import get_icon


class PandasModel(QAbstractTableModel):
    def __init__(self, data):
        super().__init__()
        self._data = data

    def rowCount(self, parent=None):
        return self._data.shape[0]

    def columnCount(self, parent=None):
        return self._data.shape[1]

    def data(self, index, role=Qt.DisplayRole):
        if index.isValid():
            if role == Qt.DisplayRole:
                val = self._data.iloc[index.row(), index.column()]
                if isinstance(val, float):
                    if abs(val) < 0.001 and val != 0:
                        return f"{val:.6f}"
                    elif abs(val) >= 10000:
                        return f"{val:,.1f}"
                    elif abs(val) >= 100:
                        return f"{val:,.2f}"
                    else:
                        return f"{val:.4f}"
                return str(val)
            elif role == Qt.TextAlignmentRole:
                return int(Qt.AlignCenter)
            elif role == Qt.ForegroundRole:
                col_name = self._data.columns[index.column()]
                val = self._data.iloc[index.row(), index.column()]
                if col_name in ("F1 Score", "Accuracy", "Precision", "Recall"):
                    if isinstance(val, (int, float)):
                        if val >= 0.8:
                            return QColor("#10b981")
                        elif val >= 0.5:
                            return QColor("#f59e0b")
                        else:
                            return QColor("#ef4444")
        return None

    def headerData(self, col, orientation, role):
        if orientation == Qt.Horizontal and role == Qt.DisplayRole:
            if col < len(self._data.columns):
                return self._data.columns[col]
            return None
        if orientation == Qt.Vertical and role == Qt.DisplayRole:
            return str(col + 1)
        return None

    def sort(self, column, order):
        if self._data.empty:
            return
        self.layoutAboutToBeChanged.emit()
        col_name = self._data.columns[column]
        ascending = (order == Qt.AscendingOrder)
        try:
            self._data = self._data.sort_values(by=col_name, ascending=ascending).reset_index(drop=True)
        except TypeError:
            pass
        self.layoutChanged.emit()


def _make_table():
    """Create a consistently styled QTableView."""
    tv = QTableView()
    tv.horizontalHeader().setSectionResizeMode(QHeaderView.Stretch)
    tv.setSortingEnabled(True)
    tv.setAlternatingRowColors(True)
    tv.setSelectionBehavior(QTableView.SelectRows)
    tv.verticalHeader().setVisible(False)
    tv.setContextMenuPolicy(Qt.CustomContextMenu)
    return tv


class ResultsPanel(QWidget):
    def __init__(self, parent=None):
        super().__init__(parent)
        self.layout = QVBoxLayout(self)
        self.layout.setContentsMargins(0, 0, 0, 0)
        self.layout.setSpacing(6)

        # ── Metric Cards (compact row) ──
        cards_frame = QFrame()
        cards_layout = QHBoxLayout(cards_frame)
        cards_layout.setContentsMargins(4, 4, 4, 4)
        cards_layout.setSpacing(6)

        self._card_runs    = MetricCard("Runs",     "0", "target",       "#7c3aed")
        self._card_avg_f1  = MetricCard("Avg F1",   "—", "chart",        "#10b981")
        self._card_avg_acc = MetricCard("Avg Acc",   "—", "check-circle", "#3b82f6")
        self._card_best    = MetricCard("Best Algo", "—", "zap",          "#f59e0b")

        for card in [self._card_runs, self._card_avg_f1, self._card_avg_acc, self._card_best]:
            card.setMinimumWidth(120)
            card.setMaximumWidth(180)
            cards_layout.addWidget(card)
        cards_layout.addStretch()
        self.layout.addWidget(cards_frame)

        # ── Tabbed Tables ──
        self._tabs = QTabWidget()

        # Tab 1: Classification Metrics
        self._tab_classify = QWidget()
        cl = QVBoxLayout(self._tab_classify)
        cl.setContentsMargins(0, 2, 0, 0); cl.setSpacing(4)
        h = QHBoxLayout(); h.addStretch()
        cl.addLayout(h)
        self.classify_table = _make_table()
        self.classify_table.customContextMenuRequested.connect(
            lambda p: self._ctx(p, self.classify_table, "classify"))
        cl.addWidget(self.classify_table)
        self._tabs.addTab(self._tab_classify, get_icon("chart", "#10b981"), "Classification")

        # Tab 2: Confusion Matrix Numbers
        self._tab_confusion = QWidget()
        cf = QVBoxLayout(self._tab_confusion)
        cf.setContentsMargins(0, 2, 0, 0); cf.setSpacing(4)
        self.confusion_table = _make_table()
        cf.addWidget(self.confusion_table)
        self._tabs.addTab(self._tab_confusion, get_icon("grid", "#3b82f6"), "Confusion")

        # Tab 3: Resource Utilization
        self._tab_resource = QWidget()
        rl = QVBoxLayout(self._tab_resource)
        rl.setContentsMargins(0, 2, 0, 0); rl.setSpacing(4)
        self.resource_table = _make_table()
        rl.addWidget(self.resource_table)
        self._tabs.addTab(self._tab_resource, get_icon("memory", "#f59e0b"), "Resources")

        # Tab 4: Current vs Best
        self._tab_compare = QWidget()
        cml = QVBoxLayout(self._tab_compare)
        cml.setContentsMargins(0, 2, 0, 0); cml.setSpacing(4)
        self.compare_table = _make_table()
        cml.addWidget(self.compare_table)
        self._tabs.addTab(self._tab_compare, get_icon("bar-chart", "#8b5cf6"), "vs Best")

        # Tab 5: Full Raw Data (all columns, horizontal scroll)
        self._tab_full = QWidget()
        fl = QVBoxLayout(self._tab_full)
        fl.setContentsMargins(0, 2, 0, 0); fl.setSpacing(4)
        h2 = QHBoxLayout(); h2.addStretch()
        copy_btn = QPushButton("  Copy CSV")
        copy_btn.setIcon(get_icon("copy", "#a0aec0"))
        copy_btn.setFixedHeight(28)
        copy_btn.setCursor(Qt.PointingHandCursor)
        copy_btn.clicked.connect(self._copy_full_csv)
        h2.addWidget(copy_btn)
        fl.addLayout(h2)
        self.full_table = _make_table()
        self.full_table.horizontalHeader().setSectionResizeMode(QHeaderView.ResizeToContents)
        self.full_table.setHorizontalScrollBarPolicy(Qt.ScrollBarAsNeeded)
        self.full_table.customContextMenuRequested.connect(
            lambda p: self._ctx(p, self.full_table, "full"))
        fl.addWidget(self.full_table)
        self._tabs.addTab(self._tab_full, get_icon("table", "#ec4899"), "Raw Data")

        self.layout.addWidget(self._tabs)

        # ── Internal dataframes ──
        self.raw_df = pd.DataFrame()
        self._classify_df = pd.DataFrame()
        self._confusion_df = pd.DataFrame()
        self._resource_df = pd.DataFrame()
        self._compare_df = pd.DataFrame()
        self._full_df = pd.DataFrame()
        self.best_results = self._load_best_results()

    # ── Best results loader ──

    def _load_best_results(self):
        best = {}
        base_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        flow_path = os.path.join(base_dir, "results", "flow_results.csv")
        ts_path = os.path.join(base_dir, "results", "timeseries_results.csv")

        def parse_file(path, ds_name):
            if os.path.exists(path):
                try:
                    df = pd.read_csv(path)
                    for _, row in df.iterrows():
                        key = (str(row.get('Algorithm', '')).strip(), ds_name)
                        f1 = float(row.get('F1_Score', 0))
                        acc = float(row.get('Accuracy', 0))
                        if key not in best or f1 > best[key]['f1']:
                            best[key] = {'f1': f1, 'acc': acc}
                except Exception as e:
                    print(f"Could not parse {path}: {e}")

        parse_file(flow_path, "Flow Dataset")
        parse_file(ts_path, "Time-Series Dataset")

        # Also load from optuna_best_hyperparams.csv for broader coverage
        optuna_path = os.path.join(base_dir, "optuna_best_hyperparams.csv")
        if os.path.exists(optuna_path):
            try:
                df = pd.read_csv(optuna_path)
                ds_map = {"Flow": "Flow Dataset", "TimeSeries": "Time-Series Dataset"}
                for _, row in df.iterrows():
                    algo = str(row.get('Algorithm', '')).strip()
                    ds = ds_map.get(str(row.get('Dataset', '')).strip(), '')
                    if not ds:
                        continue
                    f1 = float(row.get('Best_F1_Score', 0))
                    key = (algo, ds)
                    if key not in best or f1 > best[key]['f1']:
                        # Optuna CSV doesn't have accuracy, keep existing if available
                        existing_acc = best.get(key, {}).get('acc', 0.0)
                        best[key] = {'f1': f1, 'acc': existing_acc}
            except Exception as e:
                print(f"Could not parse optuna CSV: {e}")

        return best

    # ── Add result (unchanged data logic, cleaner table splits) ──

    def add_result(self, result_dict):
        # Raw storage
        df_new_raw = pd.DataFrame([result_dict])
        if self.raw_df.empty:
            self.raw_df = df_new_raw
        else:
            self.raw_df = pd.concat([self.raw_df, df_new_raw], ignore_index=True)

        algo = result_dict.get("Algorithm", "")
        ds   = result_dict.get("Dataset", "")
        ds_short = ds.split()[0] if ds else ""

        # ── 1. Classification tab: clean, focused ──
        classify_row = {
            "Algorithm":  algo,
            "Dataset":    ds_short,
            "Accuracy":   result_dict.get("Accuracy", 0.0),
            "Precision":  result_dict.get("Precision", 0.0),
            "Recall":     result_dict.get("Recall", 0.0),
            "F1 Score":   result_dict.get("F1 Score", 0.0),
            "Specificity":      result_dict.get("Specificity", 0.0),
            "Balanced Acc":     result_dict.get("Balanced Accuracy", 0.0),
            "False Alarm Rate": result_dict.get("False Alarm Rate", 0.0),
        }
        self._classify_df = pd.concat([self._classify_df, pd.DataFrame([classify_row])], ignore_index=True)
        self.classify_table.setModel(PandasModel(self._classify_df))

        # ── 2. Confusion tab ──
        confusion_row = {
            "Algorithm": algo,
            "Dataset":   ds_short,
            "TP":  int(result_dict.get("True Positives", 0)),
            "FP":  int(result_dict.get("False Positives", 0)),
            "TN":  int(result_dict.get("True Negatives", 0)),
            "FN":  int(result_dict.get("False Negatives", 0)),
            "Total": int(result_dict.get("True Positives", 0) +
                         result_dict.get("False Positives", 0) +
                         result_dict.get("True Negatives", 0) +
                         result_dict.get("False Negatives", 0)),
        }
        self._confusion_df = pd.concat([self._confusion_df, pd.DataFrame([confusion_row])], ignore_index=True)
        self.confusion_table.setModel(PandasModel(self._confusion_df))

        # ── 3. Resource tab ──
        resource_row = {
            "Algorithm":      algo,
            "Dataset":        ds_short,
            "Peak RAM (KB)":  result_dict.get("Peak RAM (KB)", 0.0),
            "Exec Time (ms)": result_dict.get("Execution Time (ms)", 0.0),
            "Latency (ns)":   result_dict.get("Latency (ns)", 0.0),
            "CPU (µs)":       result_dict.get("CPU (µs)", 0.0),
            "Performance Counter":int(result_dict.get("Performance Counter", 0)),
            "Rows":           int(result_dict.get("Rows Processed", 0)),
        }
        self._resource_df = pd.concat([self._resource_df, pd.DataFrame([resource_row])], ignore_index=True)
        self.resource_table.setModel(PandasModel(self._resource_df))

        # ── 4. Comparison tab ──
        cur_f1  = result_dict.get("F1 Score", 0.0)
        cur_acc = result_dict.get("Accuracy", 0.0)
        best_f1  = self.best_results.get((algo, ds), {}).get('f1', 0.0)
        best_acc = self.best_results.get((algo, ds), {}).get('acc', 0.0)
        if cur_f1 > best_f1:
            best_f1 = cur_f1
            best_acc = max(cur_acc, best_acc)
            self.best_results[(algo, ds)] = {'f1': best_f1, 'acc': best_acc}
        elif abs(cur_f1 - best_f1) < 1e-4:
            best_acc = max(cur_acc, best_acc)
            self.best_results[(algo, ds)] = {'f1': best_f1, 'acc': best_acc}
        elif best_acc == 0.0:
            best_acc = cur_acc
            if (algo, ds) in self.best_results:
                self.best_results[(algo, ds)]['acc'] = best_acc
            else:
                self.best_results[(algo, ds)] = {'f1': best_f1, 'acc': best_acc}

        compare_row = {
            "Algorithm":   algo,
            "Dataset":     ds_short,
            "Current F1":  cur_f1,
            "Best F1":     best_f1,
        }
        self._compare_df = pd.concat([self._compare_df, pd.DataFrame([compare_row])], ignore_index=True)
        self.compare_table.setModel(PandasModel(self._compare_df))

        # ── 5. Full raw data tab (all CSV columns) ──
        full_row = {
            "Dataset":     ds_short,
            "Algorithm":   algo,
            "Threshold":   result_dict.get("Threshold", result_dict.get("Z-score Threshold", result_dict.get("Percentile", 0.0))),
            "TP":          int(result_dict.get("True Positives", 0)),
            "FP":          int(result_dict.get("False Positives", 0)),
            "TN":          int(result_dict.get("True Negatives", 0)),
            "FN":          int(result_dict.get("False Negatives", 0)),
            "Accuracy":    cur_acc,
            "Precision":   result_dict.get("Precision", 0.0),
            "Recall":      result_dict.get("Recall", 0.0),
            "F1_Score":    cur_f1,
            "Latency_ms":  result_dict.get("Latency (ms)", 0.0),
            "CPU_us":      result_dict.get("CPU (µs)", 0.0),
            "Peak_RAM_KB": result_dict.get("Peak RAM (KB)", 0.0),
            "Disk_IO":     int(result_dict.get("Disk IO (bytes)", 0)),
            "Hyperparams": result_dict.get("Hyperparameters", ""),
        }
        self._full_df = pd.concat([self._full_df, pd.DataFrame([full_row])], ignore_index=True)
        self.full_table.setModel(PandasModel(self._full_df))

        self._update_summary_cards()

    # ── Summary cards ──

    def _update_summary_cards(self):
        if self._classify_df.empty:
            return
        n = len(self._classify_df)
        self._card_runs.set_value(str(n))

        avg_f1 = self._classify_df["F1 Score"].mean()
        c = "#10b981" if avg_f1 >= 0.8 else "#f59e0b" if avg_f1 >= 0.5 else "#ef4444"
        self._card_avg_f1.set_value(f"{avg_f1:.3f}")
        self._card_avg_f1.set_color(c)

        self._card_avg_acc.set_value(f"{self._classify_df['Accuracy'].mean():.3f}")

        best_idx = self._classify_df["F1 Score"].idxmax()
        self._card_best.set_value(
            self._classify_df.loc[best_idx, "Algorithm"],
            f"F1: {self._classify_df.loc[best_idx, 'F1 Score']:.3f}"
        )

    # ── Filtering ──

    def _filter(self, which, text):
        if which == "classify":
            src, table = self._classify_df, self.classify_table
        elif which == "full":
            src, table = self._full_df, self.full_table
        else:
            return
        if src.empty:
            return
        if text.strip():
            filtered = src[src.apply(lambda r: text.lower() in str(r.values).lower(), axis=1)]
        else:
            filtered = src
        table.setModel(PandasModel(filtered.reset_index(drop=True)))

    # ── Context menu ──

    def _ctx(self, pos, table_view, which):
        menu = QMenu(self)
        act = QAction("Copy Row", self)
        act.triggered.connect(lambda: self._copy_row(table_view, which))
        menu.addAction(act)
        menu.exec(table_view.viewport().mapToGlobal(pos))

    def _copy_row(self, table_view, which):
        idx = table_view.selectionModel().selectedRows()
        if not idx:
            return
        row = idx[0].row()
        df_map = {"classify": self._classify_df, "full": self._full_df,
                  "confusion": self._confusion_df, "resource": self._resource_df,
                  "compare": self._compare_df}
        df = df_map.get(which, pd.DataFrame())
        if row < len(df):
            text = ", ".join(f"{k}: {v}" for k, v in df.iloc[row].to_dict().items())
            cb = QApplication.clipboard()
            if cb:
                cb.setText(text)

    def _copy_full_csv(self):
        if self._full_df.empty:
            return
        cb = QApplication.clipboard()
        if cb:
            cb.setText(self._full_df.to_csv(index=False))

    # ── Clear / export (unchanged API) ──

    def clear_results(self):
        self.raw_df = pd.DataFrame()
        self._classify_df = pd.DataFrame()
        self._confusion_df = pd.DataFrame()
        self._resource_df = pd.DataFrame()
        self._compare_df = pd.DataFrame()
        self._full_df = pd.DataFrame()
        empty = PandasModel(pd.DataFrame())
        for t in [self.classify_table, self.confusion_table, self.resource_table,
                  self.compare_table, self.full_table]:
            t.setModel(empty)
        self._card_runs.set_value("0")
        self._card_avg_f1.set_value("—")
        self._card_avg_acc.set_value("—")
        self._card_best.set_value("—")

    def get_dataframe(self):
        return self.raw_df
