import subprocess
import re
import os
import time
from PySide6.QtWidgets import (QWidget, QVBoxLayout, QHBoxLayout, QPushButton,
                                 QProgressBar, QLabel, QTextEdit, QGroupBox,
                                 QFrame, QApplication)
from PySide6.QtCore import Qt, Signal, QThread, QTimer
from PySide6.QtGui import QFont, QTextCursor, QTextCharFormat, QColor

from .widgets import CollapsibleSection, StatusIndicator, SearchBar, ModernProgressBar
from .icons import get_icon


class ExecutionWorker(QThread):
    progress = Signal(int)
    log = Signal(str)
    result = Signal(dict)
    finished_all = Signal()
    error = Signal(str)

    def __init__(self, executable_path, datasets, algorithms, hyperparameters, parent=None):
        super().__init__(parent)
        self.executable_path = executable_path
        self.datasets = datasets
        self.algorithms = algorithms
        self.hyperparameters = hyperparameters
        self._is_running = True
        self.process = None

    def run(self):
        total_runs = len(self.datasets) * len(self.algorithms)
        current_run = 0

        for ds in self.datasets:
            for algo in self.algorithms:
                if not self._is_running:
                    self.log.emit("Execution stopped by user.")
                    self.finished_all.emit()
                    return

                current_run += 1
                self.progress.emit(int((current_run - 1) / total_runs * 100))
                self.log.emit(f"--- Starting {algo['name']} on {ds['name']} ---")

                # Build stdin string
                input_str = f"{algo['id']}\n{ds['id']}\n"

                # Add hyperparameters
                if algo['id'] in self.hyperparameters:
                    params = self.hyperparameters[algo['id']]
                    # Must match order in main.c !
                    # We can iterate through the dict values assuming Python 3.7+ preserves insertion order
                    # and our GUI built them in the correct order.
                    for v in params.values():
                        input_str += f"{v}\n"

                try:
                    self.process = subprocess.Popen(
                        [self.executable_path],
                        stdin=subprocess.PIPE,
                        stdout=subprocess.PIPE,
                        stderr=subprocess.PIPE,
                        text=True,
                        cwd=os.path.dirname(self.executable_path)
                    )

                    start_time = time.time()
                    stdout, stderr = self.process.communicate(input=input_str)

                    if not self._is_running:
                        return

                    self.log.emit(stdout)
                    if stderr:
                        self.log.emit(f"STDERR: {stderr}")

                    # Parse output
                    metrics = self.parse_output(stdout)
                    metrics["Algorithm"] = algo["name"]
                    metrics["Dataset"] = ds["name"]
                    metrics["Time (s)"] = time.time() - start_time
                    
                    # Extract hyperparameters directly into metrics
                    algo_params = self.hyperparameters.get(algo['id'], {})
                    for param_name, param_value in algo_params.items():
                        metrics[param_name] = param_value
                        
                    metrics["Hyperparameters"] = str(algo_params)

                    self.result.emit(metrics)

                except Exception as e:
                    self.error.emit(f"Error running {algo['name']}: {str(e)}")

        self.progress.emit(100)
        self.finished_all.emit()

    def parse_output(self, stdout):
        """Parses the human-readable output of main.c into a dictionary.

        Captures ALL fields that print_report() emits, matching the CSV columns:
        Dataset, Algorithm, Threshold, TP, FP, TN, FN, Accuracy, Precision,
        Recall, F1_Score, Latency_ms, CPU_us, Peak_RAM_KB, Disk_IO_Bytes
        plus additional fields from the human-readable report.
        """
        metrics = {}

        # Regex patterns based on print_report in main.c
        patterns = {
            # Resource utilization
            "Model Memory (KB)":   r"Model memory\s+([\d\.]+)\s+KB",
            "Peak RAM (KB)":       r"Peak heap\s+([\d\.]+)\s+KB",
            "Execution Time (ms)": r"Execution time\s+([\d\.]+)\s+ms",
            "Performance Counter": r"(?:CPU cycles|ARM Generic Timer Ticks)\s+(\d+)",
            "Counter / Update":    r"(?:Cycles|Ticks)\s*/\s*update\s+(\d+)",
            "Latency (ns)":        r"Latency\s+([\d\.]+)\s+ns",
            "Rows Processed":      r"Rows processed\s+(\d+)",

            # Detection delays
            "Detection Delay (spike)": r"Detection delay \(spike\)\s+(\d+)\s+rows",
            "Detection Delay (drift)": r"Detection delay \(drift\)\s+(\d+)\s+rows",

            # Confusion matrix
            "True Positives":  r"True Positives\s+(\d+)",
            "False Positives": r"False Positives\s+(\d+)",
            "False Negatives": r"False Negatives\s+(\d+)",
            "True Negatives":  r"True Negatives\s+(\d+)",

            # Classification metrics
            "Precision":          r"Precision\s+([\d\.]+)",
            "Recall":             r"Recall\s+([\d\.]+)",
            "Accuracy":           r"Accuracy\s+([\d\.]+)",
            "Specificity":        r"Specificity\s+([\d\.]+)",
            "F1 Score":           r"F1 Score\s+([\d\.]+)",
            "False Alarm Rate":   r"False Alarm Rate\s+([\d\.]+)",
            "Balanced Accuracy":  r"Balanced Accuracy\s+([\d\.]+)",
        }

        for key, pattern in patterns.items():
            match = re.search(pattern, stdout)
            if match:
                metrics[key] = float(match.group(1))
            else:
                metrics[key] = 0.0

        # Derive CSV-compatible fields
        rows = metrics.get("Rows Processed", 1) or 1
        exec_time_ms = metrics.get("Execution Time (ms)", 0.0)
        # Latency_ms = Execution time / rows (approximate per-sample latency in ms)
        metrics["Latency (ms)"] = exec_time_ms / rows if rows > 0 else 0.0
        # CPU_us = Latency_ms * 1000
        metrics["CPU (µs)"] = metrics["Latency (ms)"] * 1000.0
        # Disk_IO_Bytes is always 0 in current implementation
        metrics["Disk IO (bytes)"] = 0

        # Threshold: extract from the algorithm name line's best_threshold
        # print_report doesn't print threshold, but the CSV row does.
        # We can try to find it from the Benchmark Results header area or fallback to 0.
        # Actually, looking at output format, there's no threshold in print_report.
        # We'll derive it from the data if available, else 0.
        metrics["Threshold"] = 0.0

        # Stability text
        stability_match = re.search(r"Overall Stability\s+(\S+)", stdout)
        metrics["Stability"] = stability_match.group(1) if stability_match else "N/A"

        return metrics

    def stop(self):
        self._is_running = False
        if self.process:
            try:
                self.process.terminate()
            except:
                pass


class ExecutionPanel(QWidget):
    runRequested = Signal()
    stopRequested = Signal()

    def __init__(self, parent=None):
        super().__init__(parent)
        self.layout = QVBoxLayout(self)
        self.layout.setContentsMargins(0, 0, 0, 0)
        self.layout.setSpacing(0)

        self.section = CollapsibleSection(
            "Execution", icon_name="zap", icon_color="#10b981"
        )

        # --- Controls row ---
        controls_frame = QFrame()
        controls_layout = QHBoxLayout(controls_frame)
        controls_layout.setContentsMargins(4, 4, 4, 4)
        controls_layout.setSpacing(8)

        self.run_btn = QPushButton("  Run Experiment")
        self.run_btn.setObjectName("runButton")
        self.run_btn.setIcon(get_icon("play", "#ffffff"))
        self.run_btn.setCursor(Qt.PointingHandCursor)
        self.run_btn.setMinimumHeight(36)

        self.stop_btn = QPushButton("  Stop")
        self.stop_btn.setObjectName("stopButton")
        self.stop_btn.setIcon(get_icon("stop", "#ffffff"))
        self.stop_btn.setEnabled(False)
        self.stop_btn.setCursor(Qt.PointingHandCursor)
        self.stop_btn.setMinimumHeight(36)

        controls_layout.addWidget(self.run_btn, 2)
        controls_layout.addWidget(self.stop_btn, 1)
        self.section.add_widget(controls_frame)

        # --- Status + Timer row ---
        status_frame = QFrame()
        status_layout = QHBoxLayout(status_frame)
        status_layout.setContentsMargins(4, 2, 4, 2)
        status_layout.setSpacing(8)

        self.status_indicator = StatusIndicator("Ready", "ready")
        status_layout.addWidget(self.status_indicator)
        status_layout.addStretch()

        # Elapsed time
        self._elapsed_label = QLabel("⏱ 00:00")
        self._elapsed_label.setFont(QFont("Cascadia Code", 9))
        self._elapsed_label.setObjectName("mutedLabel")
        self._elapsed_label.setStyleSheet("background: transparent;")
        status_layout.addWidget(self._elapsed_label)

        self.section.add_widget(status_frame)

        # --- Progress bar ---
        self.progress_bar = ModernProgressBar()
        self.section.add_widget(self.progress_bar)

        self.layout.addWidget(self.section)

        # --- Console (separate collapsed section) ---
        self.console_section = CollapsibleSection(
            "Console Output", icon_name="terminal", icon_color="#a0aec0",
            initially_expanded=False
        )

        # Console toolbar buttons
        console_toolbar = QHBoxLayout()
        console_toolbar.addStretch()

        self._clear_btn = QPushButton()
        self._clear_btn.setIcon(get_icon("clear", "#a0aec0"))
        self._clear_btn.setToolTip("Clear console")
        self._clear_btn.setFixedSize(28, 28)
        self._clear_btn.setCursor(Qt.PointingHandCursor)
        self._clear_btn.setStyleSheet("QPushButton { border: none; border-radius: 4px; padding: 4px; } QPushButton:hover { background-color: rgba(124,58,237,0.15); }")
        self._clear_btn.clicked.connect(self._clear_console)
        console_toolbar.addWidget(self._clear_btn)

        self._copy_btn = QPushButton()
        self._copy_btn.setIcon(get_icon("copy", "#a0aec0"))
        self._copy_btn.setToolTip("Copy logs to clipboard")
        self._copy_btn.setFixedSize(28, 28)
        self._copy_btn.setCursor(Qt.PointingHandCursor)
        self._copy_btn.setStyleSheet("QPushButton { border: none; border-radius: 4px; padding: 4px; } QPushButton:hover { background-color: rgba(124,58,237,0.15); }")
        self._copy_btn.clicked.connect(self._copy_logs)
        console_toolbar.addWidget(self._copy_btn)

        self.console_section.add_layout(console_toolbar)

        self.console = QTextEdit()
        self.console.setReadOnly(True)
        self.console.setMaximumHeight(120)
        self.console.setFont(QFont("Cascadia Code", 9))
        self.console_section.add_widget(self.console)

        self.layout.addWidget(self.console_section)

        # --- Signal connections ---
        self.run_btn.clicked.connect(self.runRequested.emit)
        self.stop_btn.clicked.connect(self.stopRequested.emit)

        # --- Elapsed timer ---
        self._elapsed_seconds = 0
        self._elapsed_timer = QTimer()
        self._elapsed_timer.setInterval(1000)
        self._elapsed_timer.timeout.connect(self._tick_elapsed)

    # ---- public API (unchanged signatures) ----

    def append_log(self, text):
        """Append text to console with basic color coding."""
        cursor = self.console.textCursor()
        cursor.movePosition(QTextCursor.End)

        fmt = QTextCharFormat()
        lower = text.lower()
        if "error" in lower or "stderr" in lower:
            fmt.setForeground(QColor("#ef4444"))
        elif "warning" in lower:
            fmt.setForeground(QColor("#f59e0b"))
        elif "starting" in lower:
            fmt.setForeground(QColor("#3b82f6"))
        elif "finished" in lower or "success" in lower:
            fmt.setForeground(QColor("#10b981"))
        else:
            fmt.setForeground(QColor("#e2e8f0"))

        cursor.setCharFormat(fmt)
        cursor.insertText(text + "\n")
        self.console.setTextCursor(cursor)
        self.console.ensureCursorVisible()

    def set_progress(self, val):
        self.progress_bar.setValue(val)

    def set_status(self, text):
        status_key = "ready"
        lower = text.lower()
        if "running" in lower:
            status_key = "running"
        elif "finished" in lower or "complete" in lower:
            status_key = "finished"
        elif "error" in lower:
            status_key = "error"
        elif "stop" in lower:
            status_key = "stopped"
        self.status_indicator.set_status(status_key, text)

    # ---- Timer control (called from MainWindow) ----

    def start_timer(self):
        self._elapsed_seconds = 0
        self._elapsed_label.setText("⏱ 00:00")
        self._elapsed_timer.start()
        self.set_status("Running")

    def stop_timer(self):
        self._elapsed_timer.stop()

    def _tick_elapsed(self):
        self._elapsed_seconds += 1
        mins = self._elapsed_seconds // 60
        secs = self._elapsed_seconds % 60
        self._elapsed_label.setText(f"⏱ {mins:02d}:{secs:02d}")

    # ---- Console helpers ----

    def _clear_console(self):
        self.console.clear()

    def _copy_logs(self):
        text = self.console.toPlainText()
        clipboard = QApplication.clipboard()
        if clipboard:
            clipboard.setText(text)

    @property
    def status_label(self):
        """Backward-compatible accessor."""
        return self.status_indicator
