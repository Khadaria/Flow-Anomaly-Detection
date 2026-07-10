import os
import platform
import datetime
from PySide6.QtWidgets import (QMainWindow, QWidget, QVBoxLayout, QHBoxLayout,
                                 QSplitter, QToolBar, QMessageBox, QFileDialog,
                                 QStatusBar, QLabel, QMenuBar, QMenu, QPushButton,
                                 QApplication, QScrollArea, QTabWidget)
from PySide6.QtCore import Qt, QSize
from PySide6.QtGui import QAction, QFont, QKeySequence

from .dataset_panel import DatasetPanel
from .algorithm_panel import AlgorithmPanel
from .hyperparameter_panel import HyperparameterPanel
from .execution_panel import ExecutionPanel, ExecutionWorker
from .results_panel import ResultsPanel
from .graphs_panel import GraphsPanel

from .config_manager import ConfigManager
from .export_manager import ExportManager
from .theme import get_stylesheet, get_palette
from .icons import get_icon
from .widgets import StatusIndicator, ToastNotification


class MainWindow(QMainWindow):
    def __init__(self, theme="dark"):
        super().__init__()
        self._theme = theme
        self.setWindowTitle("Flow Anomaly Detection Dashboard")
        self.resize(1400, 900)
        self.setMinimumSize(900, 600)
        self._apply_theme()

        self.config_manager = ConfigManager()
        self.export_manager = ExportManager()

        exe = "main.exe" if platform.system() == "Windows" else "main"

        self.executable_path = os.path.abspath(
            os.path.join(os.path.dirname(__file__), "..", exe)
        )

        self._init_menubar()
        self._init_toolbar()
        self._init_ui()
        self._init_statusbar()
        self._connect_signals()

    # ==================================================================
    # Theme
    # ==================================================================

    def _apply_theme(self):
        self.setStyleSheet(get_stylesheet(self._theme))
        app = QApplication.instance()
        if app:
            app.setPalette(get_palette(self._theme))

    def _toggle_theme(self):
        self._theme = "light" if self._theme == "dark" else "dark"
        self._apply_theme()
        # Update the theme toggle icon
        icon_name = "sun" if self._theme == "dark" else "moon"
        icon_color = "#e2e8f0" if self._theme == "dark" else "#1e293b"
        self._theme_btn.setIcon(get_icon(icon_name, icon_color))
        # Update graphs theme
        self.graphs_panel.update_theme(self._theme)

    # ==================================================================
    # Menu Bar
    # ==================================================================

    def _init_menubar(self):
        menubar = self.menuBar()

        # --- File ---
        file_menu = menubar.addMenu("&File")

        save_action = QAction("Save Config", self)
        save_action.setShortcut(QKeySequence("Ctrl+S"))
        save_action.triggered.connect(self._save_config)
        file_menu.addAction(save_action)

        load_action = QAction("Load Config", self)
        load_action.setShortcut(QKeySequence("Ctrl+O"))
        load_action.triggered.connect(self._load_config)
        file_menu.addAction(load_action)

        file_menu.addSeparator()

        export_csv_action = QAction("Export CSV", self)
        export_csv_action.setShortcut(QKeySequence("Ctrl+E"))
        export_csv_action.triggered.connect(self._export_csv)
        file_menu.addAction(export_csv_action)

        export_plots_action = QAction("Export Plots", self)
        export_plots_action.setShortcut(QKeySequence("Ctrl+Shift+E"))
        export_plots_action.triggered.connect(self._export_plots)
        file_menu.addAction(export_plots_action)

        file_menu.addSeparator()

        exit_action = QAction("Exit", self)
        exit_action.setShortcut(QKeySequence("Alt+F4"))
        exit_action.triggered.connect(self.close)
        file_menu.addAction(exit_action)

        # --- View ---
        view_menu = menubar.addMenu("&View")

        self._toggle_sidebar_action = QAction("Toggle Sidebar", self)
        self._toggle_sidebar_action.setShortcut(QKeySequence("Ctrl+B"))
        self._toggle_sidebar_action.triggered.connect(self._toggle_sidebar)
        view_menu.addAction(self._toggle_sidebar_action)

        self._toggle_right_action = QAction("Toggle Right Panel", self)
        self._toggle_right_action.setShortcut(QKeySequence("Ctrl+Shift+B"))
        self._toggle_right_action.triggered.connect(self._toggle_right_panel)
        view_menu.addAction(self._toggle_right_action)

        view_menu.addSeparator()

        theme_action = QAction("Toggle Theme", self)
        theme_action.setShortcut(QKeySequence("Ctrl+T"))
        theme_action.triggered.connect(self._toggle_theme)
        view_menu.addAction(theme_action)

        # --- Run ---
        run_menu = menubar.addMenu("&Run")

        run_action = QAction("Run Experiment", self)
        run_action.setShortcut(QKeySequence("F5"))
        run_action.triggered.connect(self._run_experiment)
        run_menu.addAction(run_action)

        stop_action = QAction("Stop Experiment", self)
        stop_action.setShortcut(QKeySequence("Shift+F5"))
        stop_action.triggered.connect(self._stop_experiment)
        run_menu.addAction(stop_action)

        # --- Help ---
        help_menu = menubar.addMenu("&Help")

        about_action = QAction("About", self)
        about_action.triggered.connect(self._show_about)
        help_menu.addAction(about_action)

    # ==================================================================
    # Toolbar
    # ==================================================================

    def _init_toolbar(self):
        icon_color = "#e2e8f0" if self._theme == "dark" else "#1e293b"

        toolbar = QToolBar("Main Toolbar")
        toolbar.setMovable(False)
        toolbar.setIconSize(QSize(20, 20))
        self.addToolBar(toolbar)

        action_save = toolbar.addAction(get_icon("save", icon_color), "Save Config")
        action_save.setToolTip("Save Configuration (Ctrl+S)")
        action_save.triggered.connect(self._save_config)

        action_load = toolbar.addAction(get_icon("folder-open", icon_color), "Load Config")
        action_load.setToolTip("Load Configuration (Ctrl+O)")
        action_load.triggered.connect(self._load_config)

        toolbar.addSeparator()

        action_export_csv = toolbar.addAction(get_icon("export", icon_color), "Export CSV")
        action_export_csv.setToolTip("Export Results as CSV (Ctrl+E)")
        action_export_csv.triggered.connect(self._export_csv)

        action_export_plots = toolbar.addAction(get_icon("image", icon_color), "Export Plots")
        action_export_plots.setToolTip("Export Plots as PNG (Ctrl+Shift+E)")
        action_export_plots.triggered.connect(self._export_plots)

        toolbar.addSeparator()

        action_run = toolbar.addAction(get_icon("play", "#10b981"), "Run")
        action_run.setToolTip("Run Experiment (F5)")
        action_run.triggered.connect(self._run_experiment)

        action_stop = toolbar.addAction(get_icon("stop", "#ef4444"), "Stop")
        action_stop.setToolTip("Stop Experiment (Shift+F5)")
        action_stop.triggered.connect(self._stop_experiment)

        toolbar.addSeparator()

        # Theme toggle
        theme_icon = "sun" if self._theme == "dark" else "moon"
        self._theme_btn = toolbar.addAction(get_icon(theme_icon, icon_color), "Theme")
        self._theme_btn.setToolTip("Toggle Dark/Light Mode (Ctrl+T)")
        self._theme_btn.triggered.connect(self._toggle_theme)

    # ==================================================================
    # Main Layout
    # ==================================================================

    def _init_ui(self):
        central_widget = QWidget()
        self.setCentralWidget(central_widget)
        main_layout = QVBoxLayout(central_widget)
        main_layout.setContentsMargins(4, 4, 4, 4)
        main_layout.setSpacing(4)

        # Main horizontal splitter
        self.main_splitter = QSplitter(Qt.Horizontal)

        # --- Left Sidebar (scrollable) ---
        self.sidebar = QWidget()
        self.sidebar.setMinimumWidth(220)
        self.sidebar.setMaximumWidth(320)
        sidebar_outer_layout = QVBoxLayout(self.sidebar)
        sidebar_outer_layout.setContentsMargins(0, 0, 0, 0)
        sidebar_outer_layout.setSpacing(0)

        sidebar_scroll = QScrollArea()
        sidebar_scroll.setWidgetResizable(True)
        sidebar_scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)

        sidebar_inner = QWidget()
        sidebar_layout = QVBoxLayout(sidebar_inner)
        sidebar_layout.setContentsMargins(4, 4, 4, 4)
        sidebar_layout.setSpacing(8)

        self.dataset_panel = DatasetPanel()
        self.algorithm_panel = AlgorithmPanel()
        self.execution_panel = ExecutionPanel()

        sidebar_layout.addWidget(self.dataset_panel)
        sidebar_layout.addWidget(self.algorithm_panel)
        sidebar_layout.addWidget(self.execution_panel)
        sidebar_layout.addStretch()

        sidebar_scroll.setWidget(sidebar_inner)
        sidebar_outer_layout.addWidget(sidebar_scroll)

        # --- Central Content (tabbed: Results | Graphs) ---
        content_area = QWidget()
        content_layout = QVBoxLayout(content_area)
        content_layout.setContentsMargins(0, 0, 0, 0)
        content_layout.setSpacing(0)

        self.results_panel = ResultsPanel()
        self.graphs_panel = GraphsPanel(theme=self._theme)

        self.central_tabs = QTabWidget()
        self.central_tabs.setObjectName("centralTabs")
        self.central_tabs.addTab(self.results_panel, get_icon("table", "#10b981"), "  Results")
        self.central_tabs.addTab(self.graphs_panel, get_icon("chart", "#3b82f6"), "  Graphs")

        content_layout.addWidget(self.central_tabs)

        # --- Right Sidebar ---
        self.right_sidebar = QWidget()
        self.right_sidebar.setMinimumWidth(220)
        self.right_sidebar.setMaximumWidth(300)
        right_layout = QVBoxLayout(self.right_sidebar)
        right_layout.setContentsMargins(4, 4, 4, 4)
        right_layout.setSpacing(4)

        self.hyperparameter_panel = HyperparameterPanel()
        right_layout.addWidget(self.hyperparameter_panel)

        # --- Assemble main splitter ---
        self.main_splitter.addWidget(self.sidebar)
        self.main_splitter.addWidget(content_area)
        self.main_splitter.addWidget(self.right_sidebar)
        self.main_splitter.setSizes([260, 820, 260])
        main_layout.addWidget(self.main_splitter)

        self.dataset_panel.selection_changed.connect(self._on_dataset_selection_changed)

    def _on_dataset_selection_changed(self):
        datasets = self.dataset_panel.get_selected_datasets()
        if datasets:
            self.hyperparameter_panel.set_dataset_context(datasets[0]["id"])

        # Set default algorithms in hyperparameter panel
        self.hyperparameter_panel.update_algorithms(self.algorithm_panel.get_selected_algorithms())

    # ==================================================================
    # Status Bar
    # ==================================================================

    def _init_statusbar(self):
        self.statusbar = QStatusBar()
        self.setStatusBar(self.statusbar)

        self._status_indicator = StatusIndicator("Ready", "ready")
        self.statusbar.addWidget(self._status_indicator)

        self.statusbar.addPermanentWidget(QLabel("  "))

        self._statusbar_algo = QLabel("")
        self._statusbar_algo.setFont(QFont("Segoe UI", 9))
        self._statusbar_algo.setObjectName("mutedLabel")
        self.statusbar.addPermanentWidget(self._statusbar_algo)

        self._statusbar_elapsed = QLabel("")
        self._statusbar_elapsed.setFont(QFont("Cascadia Code", 9))
        self._statusbar_elapsed.setObjectName("mutedLabel")
        self.statusbar.addPermanentWidget(self._statusbar_elapsed)

    # ==================================================================
    # Signals
    # ==================================================================

    def _connect_signals(self):
        self.algorithm_panel.selectionChanged.connect(self.hyperparameter_panel.update_algorithms)
        self.execution_panel.runRequested.connect(self._run_experiment)
        self.execution_panel.stopRequested.connect(self._stop_experiment)

    # ==================================================================
    # View Toggles
    # ==================================================================

    def _toggle_sidebar(self):
        self.sidebar.setVisible(not self.sidebar.isVisible())

    def _toggle_right_panel(self):
        self.right_sidebar.setVisible(not self.right_sidebar.isVisible())

    # ==================================================================
    # Experiment Execution (logic unchanged)
    # ==================================================================

    def _run_experiment(self):
        if not os.path.exists(self.executable_path):
            QMessageBox.critical(self, "Error", f"Executable not found at:\n{self.executable_path}")
            return

        datasets = self.dataset_panel.get_selected_datasets()
        algorithms = self.algorithm_panel.get_selected_algorithms()

        if not datasets or not algorithms:
            QMessageBox.warning(self, "Warning", "Please select at least one dataset and one algorithm.")
            return

        hyperparameters = self.hyperparameter_panel.get_hyperparameters()

        self.execution_panel.run_btn.setEnabled(False)
        self.execution_panel.stop_btn.setEnabled(True)
        self.execution_panel.console.clear()
        
        # Clear previous run results
        self.results_panel.clear_results()
        self._update_graphs(None)
        
        self.execution_panel.start_timer()

        # Status bar update
        self._status_indicator.set_status("running", "Running")
        self._statusbar_algo.setText(f"{len(algorithms)} algo(s) × {len(datasets)} dataset(s)")

        self.worker = ExecutionWorker(self.executable_path, datasets, algorithms, hyperparameters)
        self.worker.progress.connect(self.execution_panel.set_progress)
        self.worker.log.connect(self.execution_panel.append_log)
        self.worker.result.connect(self.results_panel.add_result)
        self.worker.error.connect(self._handle_error)
        self.worker.finished_all.connect(self._update_graphs)
        self.worker.finished_all.connect(self._on_execution_finished)

        self.worker.start()

    def _update_graphs(self, _=None):
        df = self.results_panel.get_dataframe()
        self.graphs_panel.update_plots(df)

    def _stop_experiment(self):
        if hasattr(self, 'worker'):
            self.worker.stop()

    def _on_execution_finished(self):
        self.execution_panel.run_btn.setEnabled(True)
        self.execution_panel.stop_btn.setEnabled(False)
        self.execution_panel.set_status("Finished")
        self.execution_panel.stop_timer()

        # Status bar update
        self._status_indicator.set_status("finished", "Finished")
        self._statusbar_algo.setText("")

        # Toast notification
        ToastNotification.show_toast(self, "Experiment completed successfully!", "success")

        # Save to history (feature removed)
        # ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
        # self.history_panel.add_history_entry(f"Run_{ts}")

    def _handle_error(self, err_msg):
        QMessageBox.critical(self, "Execution Error", err_msg)
        self._status_indicator.set_status("error", "Error")
        ToastNotification.show_toast(self, f"Error: {err_msg[:50]}...", "error")

    # ==================================================================
    # Config Save/Load (logic unchanged)
    # ==================================================================

    def _save_config(self):
        config = {
            "datasets": self.dataset_panel.get_selected_datasets(),
            "algorithms": self.algorithm_panel.get_selected_algorithms(),
            "hyperparameters": self.hyperparameter_panel.get_hyperparameters()
        }
        name, _ = QFileDialog.getSaveFileName(self, "Save Config", self.config_manager.config_dir, "JSON Files (*.json)")
        if name:
            self.config_manager.save_config(os.path.basename(name), config)
            ToastNotification.show_toast(self, "Configuration saved!", "success")

    def _load_config(self):
        name, _ = QFileDialog.getOpenFileName(self, "Load Config", self.config_manager.config_dir, "JSON Files (*.json)")
        if name:
            config = self.config_manager.load_config(os.path.basename(name))
            if config:
                self.dataset_panel.set_selected_datasets(config.get("datasets", []))
                self.algorithm_panel.set_selected_algorithms(config.get("algorithms", []))
                self.hyperparameter_panel.set_hyperparameters(config.get("hyperparameters", {}))
                ToastNotification.show_toast(self, "Configuration loaded!", "info")

    # ==================================================================
    # Export (logic unchanged)
    # ==================================================================

    def _export_csv(self):
        df = self.results_panel.get_dataframe()
        if df.empty:
            QMessageBox.warning(self, "Warning", "No results to export.")
            return

        name, _ = QFileDialog.getSaveFileName(self, "Export CSV", self.export_manager.output_dir, "CSV Files (*.csv)")
        if name:
            self.export_manager.export_csv(df, os.path.basename(name))
            ToastNotification.show_toast(self, "CSV exported successfully!", "success")

    def _export_plots(self):
        figs = self.graphs_panel.get_figures()
        if not figs:
            QMessageBox.warning(self, "Warning", "No plots to export.")
            return

        name, _ = QFileDialog.getSaveFileName(self, "Export Plots Base Name", self.export_manager.output_dir, "PNG Files (*.png)")
        if name:
            base = os.path.splitext(os.path.basename(name))[0]
            labels = ["exec_time", "accuracy_f1", "precision_recall", "confusion",
                      "tp_fp_tn_fn", "tp_vs_fp", "peak_ram", "latency_cpu",
                      "threshold", "radar", "disk_io"]
            for fig, label in zip(figs, labels):
                self.export_manager.export_figure(fig, f"{base}_{label}.png")
            ToastNotification.show_toast(self, "Plots exported successfully!", "success")

    # ==================================================================
    # Help
    # ==================================================================

    def _show_about(self):
        QMessageBox.about(
            self,
            "About Flow Anomaly Detection Dashboard",
            "<h3>Flow Anomaly Detection Dashboard</h3>"
            "<p>A professional desktop application for evaluating and comparing "
            "network anomaly detection algorithms.</p>"
            "<p><b>Features:</b></p>"
            "<ul>"
            "<li>15 anomaly detection algorithms</li>"
            "<li>Configurable hyperparameters</li>"
            "<li>Real-time execution monitoring</li>"
            "<li>Interactive visualizations</li>"
            "<li>CSV & plot export</li>"
            "</ul>"
            "<p style='color: #888;'>Built with PySide6 + Matplotlib</p>"
        )
