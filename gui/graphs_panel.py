import matplotlib
matplotlib.use('QtAgg')
from matplotlib.backends.backend_qt5agg import FigureCanvasQTAgg as FigureCanvas
from matplotlib.backends.backend_qt5agg import NavigationToolbar2QT as NavigationToolbar
from matplotlib.figure import Figure
from PySide6.QtWidgets import (QWidget, QVBoxLayout, QHBoxLayout, QTabWidget,
                                 QPushButton, QDialog, QLabel, QStackedWidget,
                                 QFrame)
from PySide6.QtCore import Qt
from PySide6.QtGui import QFont
import pandas as pd
import numpy as np

from .theme import get_mpl_colors
from .icons import get_icon


class MplCanvas(FigureCanvas):
    def __init__(self, parent=None, width=5, height=4, dpi=100, theme="dark"):
        self.fig = Figure(figsize=(width, height), dpi=dpi)
        self._theme = theme
        self._apply_theme()
        self.axes = self.fig.add_subplot(111)
        self._style_axes(self.axes)
        super().__init__(self.fig)

    def _apply_theme(self):
        colors = get_mpl_colors(self._theme)
        self.fig.patch.set_facecolor(colors["fig_bg"])

    def _style_axes(self, ax):
        colors = get_mpl_colors(self._theme)
        ax.set_facecolor(colors["axes_bg"])
        ax.tick_params(colors=colors["text"], labelsize=8)
        ax.xaxis.label.set_color(colors["text"])
        ax.yaxis.label.set_color(colors["text"])
        ax.title.set_color(colors["title"])
        ax.title.set_fontsize(11)
        ax.title.set_fontweight('bold')
        for spine in ax.spines.values():
            spine.set_edgecolor(colors["spine"])
            spine.set_linewidth(0.5)

    def update_theme(self, theme):
        self._theme = theme
        self._apply_theme()
        self._style_axes(self.axes)
        self.draw()


def _make_chart_widget(parent, canvas):
    """Wrap a canvas with toolbar and fullscreen button."""
    w = QWidget()
    lay = QVBoxLayout(w)
    lay.setContentsMargins(2, 2, 2, 2)
    lay.setSpacing(2)

    # Top row: fullscreen button
    top = QHBoxLayout()
    top.addStretch()
    fs_btn = QPushButton()
    fs_btn.setIcon(get_icon("expand", "#a0aec0"))
    fs_btn.setToolTip("Fullscreen")
    fs_btn.setFixedSize(26, 26)
    fs_btn.setCursor(Qt.PointingHandCursor)
    fs_btn.setStyleSheet("QPushButton{border:none;border-radius:4px;padding:3px}QPushButton:hover{background:rgba(124,58,237,.15)}")
    fs_btn.clicked.connect(lambda: _fullscreen(parent, canvas))
    top.addWidget(fs_btn)
    lay.addLayout(top)

    lay.addWidget(canvas, 1)
    return w


def _fullscreen(parent, canvas):
    d = QDialog(parent)
    d.setWindowTitle("Chart — Fullscreen")
    d.resize(1000, 700)
    dl = QVBoxLayout(d)
    dl.setContentsMargins(0, 0, 0, 0)
    dl.addWidget(FigureCanvas(canvas.fig))
    d.exec()


class GraphsPanel(QWidget):
    def __init__(self, parent=None, theme="dark"):
        super().__init__(parent)
        self._theme = theme
        self._all_canvases = []

        root = QVBoxLayout(self)
        root.setContentsMargins(0, 0, 0, 0)
        root.setSpacing(2)

        # ── Top-level category selector (3 buttons) ──
        cat_bar = QHBoxLayout()
        cat_bar.setSpacing(4)

        self._cat_btns = []
        categories = [
            ("Performance",    "chart",  "#10b981"),
            ("Classification", "target", "#3b82f6"),
            ("Resources",      "memory", "#f59e0b"),
        ]
        for i, (label, icon, color) in enumerate(categories):
            btn = QPushButton(f"  {label}")
            btn.setIcon(get_icon(icon, color))
            btn.setCursor(Qt.PointingHandCursor)
            btn.setCheckable(True)
            btn.setChecked(i == 0)
            btn.setMinimumHeight(32)
            btn.setStyleSheet(f"""
                QPushButton {{
                    border: 1px solid transparent;
                    border-radius: 6px;
                    padding: 5px 14px;
                    font-weight: 600;
                    font-size: 9pt;
                }}
                QPushButton:checked {{
                    background-color: rgba(124, 58, 237, 0.15);
                    border-color: #7c3aed;
                    color: #a78bfa;
                }}
                QPushButton:hover:!checked {{
                    background-color: rgba(124, 58, 237, 0.07);
                }}
            """)
            btn.clicked.connect(lambda checked, idx=i: self._switch_category(idx))
            cat_bar.addWidget(btn)
            self._cat_btns.append(btn)
        cat_bar.addStretch()
        root.addLayout(cat_bar)

        # ── Stacked widget for categories ──
        self._stack = QStackedWidget()

        # ─── Category 0: Performance ───
        perf_tabs = QTabWidget()
        c = self._mk(theme); self.perf_canvas = c
        perf_tabs.addTab(_make_chart_widget(self, c), "Exec Time")
        c = self._mk(theme); self.metrics_canvas = c
        perf_tabs.addTab(_make_chart_widget(self, c), "Accuracy / F1")
        c = self._mk(theme); self.radar_canvas = c
        perf_tabs.addTab(_make_chart_widget(self, c), "Radar Overview")
        self._stack.addWidget(perf_tabs)

        # ─── Category 1: Classification ───
        class_tabs = QTabWidget()
        c = self._mk(theme); self.pr_canvas = c
        class_tabs.addTab(_make_chart_widget(self, c), "Precision / Recall")
        c = self._mk(theme); self.confusion_canvas = c
        class_tabs.addTab(_make_chart_widget(self, c), "Confusion Matrix")
        c = self._mk(theme); self.cfm_bar_canvas = c
        class_tabs.addTab(_make_chart_widget(self, c), "TP / FP / TN / FN")
        c = self._mk(theme); self.scatter_canvas = c
        class_tabs.addTab(_make_chart_widget(self, c), "TP vs FP")
        self._stack.addWidget(class_tabs)

        # ─── Category 2: Resources ───
        res_tabs = QTabWidget()
        c = self._mk(theme); self.ram_canvas = c
        res_tabs.addTab(_make_chart_widget(self, c), "Peak RAM")
        c = self._mk(theme); self.latency_canvas = c
        res_tabs.addTab(_make_chart_widget(self, c), "Latency & CPU")
        c = self._mk(theme); self.threshold_canvas = c
        res_tabs.addTab(_make_chart_widget(self, c), "Threshold")
        c = self._mk(theme); self.disk_canvas = c
        res_tabs.addTab(_make_chart_widget(self, c), "Disk IO")
        self._stack.addWidget(res_tabs)

        root.addWidget(self._stack, 1)

    def _mk(self, theme):
        """Create and register a canvas."""
        c = MplCanvas(self, width=6, height=4, dpi=100, theme=theme)
        self._all_canvases.append(c)
        return c

    def _switch_category(self, idx):
        for i, btn in enumerate(self._cat_btns):
            btn.setChecked(i == idx)
        self._stack.setCurrentIndex(idx)

    # ── Labels helper ──

    def _labels(self, df):
        return df['Algorithm'] + " (" + df['Dataset'].str.split().str[0] + ")"

    def _get_colors(self):
        return get_mpl_colors(self._theme)

    # ── Update all ──

    def update_plots(self, df: pd.DataFrame):
        if df.empty:
            return
        self._plot_perf(df)
        self._plot_metrics(df)
        self._plot_radar(df)
        self._plot_pr(df)
        self._plot_confusion(df)
        self._plot_cfm_bars(df)
        self._plot_scatter(df)
        self._plot_ram(df)
        self._plot_latency(df)
        self._plot_threshold(df)
        self._plot_disk(df)

    # ── Performance category ──

    def _plot_perf(self, df):
        ax = self.perf_canvas.axes; ax.clear()
        self.perf_canvas._style_axes(ax)
        c = self._get_colors()
        if 'Time (s)' in df.columns:
            labels = self._labels(df); y = np.arange(len(labels))
            bc = [c["palette"][i % len(c["palette"])] for i in range(len(labels))]
            ax.barh(y, df['Time (s)'], color=bc, edgecolor='none', height=0.6)
            ax.set_yticks(y); ax.set_yticklabels(labels, fontsize=8)
            ax.invert_yaxis(); ax.set_xlabel('Time (s)'); ax.set_title('Execution Time')
            ax.grid(axis='x', ls='--', alpha=.2, color=c["grid"])
        self.perf_canvas.fig.tight_layout(); self.perf_canvas.draw()

    def _plot_metrics(self, df):
        ax = self.metrics_canvas.axes; ax.clear()
        self.metrics_canvas._style_axes(ax)
        c = self._get_colors()
        if 'Accuracy' in df.columns and 'F1 Score' in df.columns:
            labels = self._labels(df); x = np.arange(len(labels)); w = 0.35
            ax.bar(x-w/2, df['Accuracy'], w, label='Accuracy', color=c["palette"][4], edgecolor='none')
            ax.bar(x+w/2, df['F1 Score'], w, label='F1 Score', color=c["palette"][0], edgecolor='none')
            ax.set_ylabel('Score'); ax.set_title('Accuracy & F1 Score')
            ax.set_xticks(x); ax.set_xticklabels(labels, rotation=45, ha='right', fontsize=7)
            ax.legend(facecolor=c["axes_bg"], edgecolor=c["spine"], labelcolor=c["text"], fontsize=8)
            ax.set_ylim(0, 1.1); ax.grid(axis='y', ls='--', alpha=.2, color=c["grid"])
        self.metrics_canvas.fig.tight_layout(); self.metrics_canvas.draw()

    def _plot_radar(self, df):
        self.radar_canvas.fig.clear()
        c = self._get_colors()
        available = [col for col in ['Accuracy','Precision','Recall','F1 Score','Specificity','Balanced Accuracy']
                     if col in df.columns]
        if len(available) < 3 or df.empty:
            ax = self.radar_canvas.fig.add_subplot(111)
            self.radar_canvas._style_axes(ax)
            ax.text(.5,.5,'Not enough data', ha='center', va='center', fontsize=12,
                    color=c["text_muted"], transform=ax.transAxes)
            self.radar_canvas.draw(); return
        n_algos = min(len(df), 5); subset = df.tail(n_algos)
        N = len(available)
        angles = np.linspace(0, 2*np.pi, N, endpoint=False).tolist(); angles += angles[:1]
        ax = self.radar_canvas.fig.add_subplot(111, polar=True)
        ax.set_facecolor(c["axes_bg"])
        self.radar_canvas.fig.patch.set_facecolor(c["fig_bg"])
        for idx, (_, row) in enumerate(subset.iterrows()):
            vals = [float(row.get(col, 0)) for col in available]; vals += vals[:1]
            color = c["palette"][idx % len(c["palette"])]
            ax.plot(angles, vals, 'o-', lw=2, color=color, label=row.get('Algorithm', f'#{idx+1}'))
            ax.fill(angles, vals, alpha=.1, color=color)
        ax.set_xticks(angles[:-1]); ax.set_xticklabels(available, fontsize=7, color=c["text"])
        ax.set_ylim(0, 1.1); ax.set_title('Radar Overview', color=c["title"], fontsize=11, fontweight='bold', pad=20)
        ax.legend(loc='upper right', bbox_to_anchor=(1.3, 1.1), facecolor=c["axes_bg"],
                  edgecolor=c["spine"], labelcolor=c["text"], fontsize=7)
        ax.tick_params(colors=c["text"])
        ax.yaxis.grid(True, color=c["grid"], alpha=.3); ax.xaxis.grid(True, color=c["grid"], alpha=.3)
        self.radar_canvas.fig.tight_layout(); self.radar_canvas.draw()

    # ── Classification category ──

    def _plot_pr(self, df):
        ax = self.pr_canvas.axes; ax.clear(); self.pr_canvas._style_axes(ax); c = self._get_colors()
        if 'Precision' in df.columns and 'Recall' in df.columns:
            labels = self._labels(df); x = np.arange(len(labels)); w = 0.35
            ax.bar(x-w/2, df['Precision'], w, label='Precision', color=c["palette"][6], edgecolor='none')
            ax.bar(x+w/2, df['Recall'], w, label='Recall', color=c["palette"][7], edgecolor='none')
            ax.set_ylabel('Score'); ax.set_title('Precision & Recall')
            ax.set_xticks(x); ax.set_xticklabels(labels, rotation=45, ha='right', fontsize=7)
            ax.legend(facecolor=c["axes_bg"], edgecolor=c["spine"], labelcolor=c["text"], fontsize=8)
            ax.set_ylim(0, 1.1); ax.grid(axis='y', ls='--', alpha=.2, color=c["grid"])
        self.pr_canvas.fig.tight_layout(); self.pr_canvas.draw()

    def _plot_confusion(self, df):
        ax = self.confusion_canvas.axes; ax.clear(); self.confusion_canvas._style_axes(ax)
        c = self._get_colors()
        req = ['True Positives','False Positives','True Negatives','False Negatives']
        if all(col in df.columns for col in req):
            last = df.iloc[-1]
            tp, fp = int(last['True Positives']), int(last['False Positives'])
            tn, fn = int(last['True Negatives']), int(last['False Negatives'])
            algo = last.get('Algorithm', 'Last')
            m = np.array([[tn, fp], [fn, tp]])
            ax.imshow(m, cmap='RdYlGn', aspect='auto')
            ax.set_xticks([0,1]); ax.set_yticks([0,1])
            ax.set_xticklabels(['Pred Normal','Pred Anomaly'], fontsize=8)
            ax.set_yticklabels(['Act Normal','Act Anomaly'], fontsize=8)
            ax.set_title(f'Confusion Matrix — {algo}')
            for i in range(2):
                for j in range(2):
                    tc = '#1e1e2e' if m[i,j] > m.max()*.5 else '#e2e8f0'
                    ax.text(j, i, str(m[i,j]), ha='center', va='center', fontsize=14, fontweight='bold', color=tc)
        self.confusion_canvas.fig.tight_layout(); self.confusion_canvas.draw()

    def _plot_cfm_bars(self, df):
        ax = self.cfm_bar_canvas.axes; ax.clear(); self.cfm_bar_canvas._style_axes(ax); c = self._get_colors()
        req = ['True Positives','False Positives','True Negatives','False Negatives']
        if all(col in df.columns for col in req):
            labels = self._labels(df); x = np.arange(len(labels)); w = 0.6
            tp = df['True Positives'].values; fp = df['False Positives'].values
            tn = df['True Negatives'].values; fn = df['False Negatives'].values
            ax.bar(x, tp, w, label='TP', color='#10b981')
            ax.bar(x, fp, w, bottom=tp, label='FP', color='#ef4444')
            ax.bar(x, tn, w, bottom=tp+fp, label='TN', color='#3b82f6')
            ax.bar(x, fn, w, bottom=tp+fp+tn, label='FN', color='#f59e0b')
            ax.set_ylabel('Count'); ax.set_title('TP / FP / TN / FN Breakdown')
            ax.set_xticks(x); ax.set_xticklabels(labels, rotation=45, ha='right', fontsize=7)
            ax.legend(facecolor=c["axes_bg"], edgecolor=c["spine"], labelcolor=c["text"], fontsize=8)
            ax.grid(axis='y', ls='--', alpha=.2, color=c["grid"])
        self.cfm_bar_canvas.fig.tight_layout(); self.cfm_bar_canvas.draw()

    def _plot_scatter(self, df):
        ax = self.scatter_canvas.axes; ax.clear(); self.scatter_canvas._style_axes(ax); c = self._get_colors()
        if 'True Positives' in df.columns and 'False Positives' in df.columns:
            tp, fp = df['True Positives'], df['False Positives']
            labels = df['Algorithm']; p = c["palette"]
            pc = [p[i % len(p)] for i in range(len(labels))]
            ax.scatter(fp, tp, c=pc, s=120, edgecolors='#fff', linewidth=1.5, zorder=5)
            for i, txt in enumerate(labels):
                ax.annotate(txt, (fp.iloc[i], tp.iloc[i]), xytext=(5,5),
                            textcoords='offset points', color=c["text"], fontsize=8)
            ax.set_xlabel('False Positives'); ax.set_ylabel('True Positives')
            ax.set_title('TP vs FP Tradeoff')
            ax.grid(True, ls='--', alpha=.15, color=c["grid"])
        self.scatter_canvas.fig.tight_layout(); self.scatter_canvas.draw()

    # ── Resources category ──

    def _plot_ram(self, df):
        ax = self.ram_canvas.axes; ax.clear(); self.ram_canvas._style_axes(ax); c = self._get_colors()
        col = next((x for x in ['Peak RAM (KB)','Memory (KB)'] if x in df.columns), None)
        if col:
            labels = self._labels(df); y = np.arange(len(labels)); p = c["palette"]
            bc = [p[(i+3)%len(p)] for i in range(len(labels))]
            ax.barh(y, df[col], color=bc, edgecolor='none', height=0.6)
            ax.set_yticks(y); ax.set_yticklabels(labels, fontsize=8)
            ax.invert_yaxis(); ax.set_xlabel('KB'); ax.set_title('Peak Memory Usage')
            ax.grid(axis='x', ls='--', alpha=.2, color=c["grid"])
        self.ram_canvas.fig.tight_layout(); self.ram_canvas.draw()

    def _plot_latency(self, df):
        ax = self.latency_canvas.axes; ax.clear(); self.latency_canvas._style_axes(ax); c = self._get_colors()
        lat = next((x for x in ['Latency (ns)','Latency (ms)'] if x in df.columns), None)
        cpu = next((x for x in ['CPU (µs)','CPU_us'] if x in df.columns), None)
        if lat:
            labels = self._labels(df); x = np.arange(len(labels)); w = 0.35
            ax.bar(x-w/2, df[lat], w, label=lat, color=c["palette"][6], edgecolor='none')
            if cpu:
                ax2 = ax.twinx()
                ax2.bar(x+w/2, df[cpu], w, label=cpu, color=c["palette"][9], edgecolor='none')
                ax2.set_ylabel(cpu, color=c["palette"][9])
                ax2.tick_params(axis='y', colors=c["palette"][9])
                l1, lb1 = ax.get_legend_handles_labels(); l2, lb2 = ax2.get_legend_handles_labels()
                ax.legend(l1+l2, lb1+lb2, facecolor=c["axes_bg"], edgecolor=c["spine"],
                          labelcolor=c["text"], fontsize=8)
            ax.set_ylabel(lat, color=c["palette"][6])
            ax.set_title('Latency & CPU'); ax.set_xticks(x)
            ax.set_xticklabels(labels, rotation=45, ha='right', fontsize=7)
            ax.grid(axis='y', ls='--', alpha=.2, color=c["grid"])
        self.latency_canvas.fig.tight_layout(); self.latency_canvas.draw()

    def _plot_threshold(self, df):
        ax = self.threshold_canvas.axes; ax.clear(); self.threshold_canvas._style_axes(ax); c = self._get_colors()
        if 'Threshold' not in df.columns:
            ax.text(.5,.5,'Threshold data not available', ha='center', va='center',
                    fontsize=12, color=c["text_muted"], transform=ax.transAxes)
        else:
            labels = self._labels(df); x = np.arange(len(labels)); p = c["palette"]
            bc = [p[(i+5)%len(p)] for i in range(len(labels))]
            ax.bar(x, df['Threshold'], color=bc, edgecolor='none', width=0.6)
            ax.set_ylabel('Threshold'); ax.set_title('Threshold per Algorithm')
            ax.set_xticks(x); ax.set_xticklabels(labels, rotation=45, ha='right', fontsize=7)
            tmax, tmin = df['Threshold'].max(), df['Threshold'].min()
            if tmax > 0 and tmin > 0 and tmax/(tmin+1e-10) > 100:
                ax.set_yscale('log'); ax.set_ylabel('Threshold (log)')
            ax.grid(axis='y', ls='--', alpha=.2, color=c["grid"])
        self.threshold_canvas.fig.tight_layout(); self.threshold_canvas.draw()

    def _plot_disk(self, df):
        ax = self.disk_canvas.axes; ax.clear(); self.disk_canvas._style_axes(ax); c = self._get_colors()
        col = next((x for x in ['Disk IO (bytes)','Disk_IO_Bytes'] if x in df.columns), None)
        if col and df[col].sum() > 0:
            labels = self._labels(df); x = np.arange(len(labels)); p = c["palette"]
            bc = [p[(i+7)%len(p)] for i in range(len(labels))]
            ax.bar(x, df[col], color=bc, edgecolor='none', width=0.6)
            ax.set_xticks(x); ax.set_xticklabels(labels, rotation=45, ha='right', fontsize=7)
            ax.set_ylabel('Bytes'); ax.grid(axis='y', ls='--', alpha=.2, color=c["grid"])
        else:
            ax.text(.5,.5,'All Disk IO = 0 bytes', ha='center', va='center',
                    fontsize=12, color=c["text_muted"], transform=ax.transAxes)
        ax.set_title('Disk IO')
        self.disk_canvas.fig.tight_layout(); self.disk_canvas.draw()

    # ── Theme & export ──

    def update_theme(self, theme):
        self._theme = theme
        for c in self._all_canvases:
            c.update_theme(theme)

    def get_figures(self):
        return [c.fig for c in self._all_canvases]
