"""
Design token system and theme engine for the Flow Anomaly Detection Dashboard.
Supports dark and light modes with seamless switching.
"""

from PySide6.QtGui import QPalette, QColor

# ---------------------------------------------------------------------------
# Design Tokens
# ---------------------------------------------------------------------------

DARK_TOKENS = {
    # Backgrounds
    "bg_primary":       "#1e1e2e",
    "bg_secondary":     "#252536",
    "bg_surface":       "#2a2a3d",
    "bg_surface_hover": "#32324a",
    "bg_elevated":      "#313147",
    "bg_input":         "#1a1a2e",

    # Borders
    "border":           "#3a3a52",
    "border_light":     "#44445e",
    "border_focus":     "#7c3aed",

    # Text
    "text_primary":     "#e2e8f0",
    "text_secondary":   "#a0aec0",
    "text_muted":       "#6b7280",
    "text_accent":      "#a78bfa",

    # Accent
    "accent":           "#7c3aed",
    "accent_hover":     "#8b5cf6",
    "accent_pressed":   "#6d28d9",
    "accent_subtle":    "#7c3aed26",

    # Semantic
    "success":          "#10b981",
    "success_bg":       "#10b98120",
    "error":            "#ef4444",
    "error_bg":         "#ef444420",
    "warning":          "#f59e0b",
    "warning_bg":       "#f59e0b20",
    "info":             "#3b82f6",
    "info_bg":          "#3b82f620",

    # Buttons
    "btn_primary_bg":   "#7c3aed",
    "btn_primary_hover":"#8b5cf6",
    "btn_primary_text": "#ffffff",
    "btn_default_bg":   "#2a2a3d",
    "btn_default_hover":"#32324a",
    "btn_default_text": "#e2e8f0",
    "btn_success_bg":   "#059669",
    "btn_success_hover":"#10b981",
    "btn_danger_bg":    "#dc2626",
    "btn_danger_hover": "#ef4444",

    # Scrollbar
    "scrollbar_bg":     "#1e1e2e",
    "scrollbar_handle": "#3a3a52",
    "scrollbar_hover":  "#7c3aed",

    # Tab
    "tab_bg":           "#252536",
    "tab_active_bg":    "#2a2a3d",
    "tab_border":       "#3a3a52",
    "tab_active_text":  "#a78bfa",
    "tab_text":         "#a0aec0",

    # Progress
    "progress_bg":      "#1a1a2e",
    "progress_chunk":   "#7c3aed",

    # Selection
    "highlight":        "#7c3aed",
    "highlight_text":   "#ffffff",

    # Misc
    "shadow":           "rgba(0, 0, 0, 0.3)",
    "separator":        "#3a3a52",
    "tooltip_bg":       "#313147",
    "tooltip_border":   "#7c3aed",
    "card_bg":          "#2a2a3d",
    "card_border":      "#3a3a52",
}

LIGHT_TOKENS = {
    # Backgrounds
    "bg_primary":       "#f8fafc",
    "bg_secondary":     "#f1f5f9",
    "bg_surface":       "#ffffff",
    "bg_surface_hover": "#f1f5f9",
    "bg_elevated":      "#ffffff",
    "bg_input":         "#ffffff",

    # Borders
    "border":           "#e2e8f0",
    "border_light":     "#cbd5e1",
    "border_focus":     "#7c3aed",

    # Text
    "text_primary":     "#1e293b",
    "text_secondary":   "#475569",
    "text_muted":       "#94a3b8",
    "text_accent":      "#6d28d9",

    # Accent
    "accent":           "#7c3aed",
    "accent_hover":     "#6d28d9",
    "accent_pressed":   "#5b21b6",
    "accent_subtle":    "#7c3aed15",

    # Semantic
    "success":          "#059669",
    "success_bg":       "#d1fae5",
    "error":            "#dc2626",
    "error_bg":         "#fee2e2",
    "warning":          "#d97706",
    "warning_bg":       "#fef3c7",
    "info":             "#2563eb",
    "info_bg":          "#dbeafe",

    # Buttons
    "btn_primary_bg":   "#7c3aed",
    "btn_primary_hover":"#6d28d9",
    "btn_primary_text": "#ffffff",
    "btn_default_bg":   "#f1f5f9",
    "btn_default_hover":"#e2e8f0",
    "btn_default_text": "#1e293b",
    "btn_success_bg":   "#059669",
    "btn_success_hover":"#047857",
    "btn_danger_bg":    "#dc2626",
    "btn_danger_hover": "#b91c1c",

    # Scrollbar
    "scrollbar_bg":     "#f1f5f9",
    "scrollbar_handle": "#cbd5e1",
    "scrollbar_hover":  "#7c3aed",

    # Tab
    "tab_bg":           "#f1f5f9",
    "tab_active_bg":    "#ffffff",
    "tab_border":       "#e2e8f0",
    "tab_active_text":  "#6d28d9",
    "tab_text":         "#475569",

    # Progress
    "progress_bg":      "#e2e8f0",
    "progress_chunk":   "#7c3aed",

    # Selection
    "highlight":        "#7c3aed",
    "highlight_text":   "#ffffff",

    # Misc
    "shadow":           "rgba(0, 0, 0, 0.08)",
    "separator":        "#e2e8f0",
    "tooltip_bg":       "#1e293b",
    "tooltip_border":   "#7c3aed",
    "card_bg":          "#ffffff",
    "card_border":      "#e2e8f0",
}


def get_tokens(theme="dark"):
    """Return the token dict for the requested theme."""
    return DARK_TOKENS if theme == "dark" else LIGHT_TOKENS


def get_palette(theme="dark"):
    """Build and return a QPalette for the requested theme."""
    t = get_tokens(theme)
    palette = QPalette()
    palette.setColor(QPalette.Window,          QColor(t["bg_primary"]))
    palette.setColor(QPalette.WindowText,      QColor(t["text_primary"]))
    palette.setColor(QPalette.Base,            QColor(t["bg_input"]))
    palette.setColor(QPalette.AlternateBase,   QColor(t["bg_secondary"]))
    palette.setColor(QPalette.ToolTipBase,     QColor(t["tooltip_bg"]))
    palette.setColor(QPalette.ToolTipText,     QColor(t["text_primary"]))
    palette.setColor(QPalette.Text,            QColor(t["text_primary"]))
    palette.setColor(QPalette.Button,          QColor(t["btn_default_bg"]))
    palette.setColor(QPalette.ButtonText,      QColor(t["btn_default_text"]))
    palette.setColor(QPalette.BrightText,      QColor(t["error"]))
    palette.setColor(QPalette.Link,            QColor(t["accent"]))
    palette.setColor(QPalette.Highlight,       QColor(t["highlight"]))
    palette.setColor(QPalette.HighlightedText, QColor(t["highlight_text"]))
    return palette


# ---------------------------------------------------------------------------
# Matplotlib theme helper
# ---------------------------------------------------------------------------

def get_mpl_colors(theme="dark"):
    """Return a dict of matplotlib-friendly colors for the given theme."""
    t = get_tokens(theme)
    return {
        "fig_bg":       t["bg_surface"],
        "axes_bg":      t["bg_surface"],
        "text":         t["text_primary"],
        "text_muted":   t["text_secondary"],
        "grid":         t["border"],
        "spine":        t["border_light"],
        "title":        t["text_accent"],
        "accent":       t["accent"],
        # Chart palette — a curated sequence for data series
        "palette": [
            "#7c3aed", "#10b981", "#f59e0b", "#ef4444",
            "#3b82f6", "#ec4899", "#06b6d4", "#84cc16",
            "#f97316", "#8b5cf6", "#14b8a6", "#e11d48",
        ],
    }


# ---------------------------------------------------------------------------
# Stylesheet generator
# ---------------------------------------------------------------------------

def get_stylesheet(theme="dark"):
    """Generate the full QSS stylesheet interpolated with design tokens."""
    t = get_tokens(theme)
    return f"""
    /* ---- Global ---- */
    QWidget {{
        font-family: 'Segoe UI', 'Inter', 'Roboto', 'Helvetica Neue', Arial, sans-serif;
        font-size: 10pt;
        color: {t["text_primary"]};
        background-color: transparent;
    }}
    QMainWindow {{
        background-color: {t["bg_primary"]};
    }}

    /* ---- Tooltips ---- */
    QToolTip {{
        color: {t["text_primary"]};
        background-color: {t["tooltip_bg"]};
        border: 1px solid {t["tooltip_border"]};
        padding: 6px 10px;
        border-radius: 6px;
        font-size: 9pt;
    }}

    /* ---- Menu Bar ---- */
    QMenuBar {{
        background-color: {t["bg_secondary"]};
        color: {t["text_primary"]};
        border-bottom: 1px solid {t["border"]};
        padding: 2px 0px;
        font-size: 10pt;
    }}
    QMenuBar::item {{
        padding: 6px 12px;
        border-radius: 4px;
        margin: 2px 1px;
    }}
    QMenuBar::item:selected {{
        background-color: {t["bg_surface_hover"]};
    }}
    QMenu {{
        background-color: {t["bg_elevated"]};
        border: 1px solid {t["border"]};
        border-radius: 8px;
        padding: 4px;
    }}
    QMenu::item {{
        padding: 8px 32px 8px 16px;
        border-radius: 4px;
        margin: 2px 4px;
    }}
    QMenu::item:selected {{
        background-color: {t["accent_subtle"]};
        color: {t["text_accent"]};
    }}
    QMenu::separator {{
        height: 1px;
        background: {t["border"]};
        margin: 4px 8px;
    }}

    /* ---- Toolbar ---- */
    QToolBar {{
        background-color: {t["bg_secondary"]};
        border-bottom: 1px solid {t["border"]};
        padding: 4px 8px;
        spacing: 4px;
    }}
    QToolBar::separator {{
        width: 1px;
        background: {t["border"]};
        margin: 4px 6px;
    }}
    QToolButton {{
        background-color: transparent;
        border: 1px solid transparent;
        border-radius: 6px;
        padding: 6px 10px;
        color: {t["text_secondary"]};
        font-weight: 500;
    }}
    QToolButton:hover {{
        background-color: {t["bg_surface_hover"]};
        border-color: {t["border"]};
        color: {t["text_primary"]};
    }}
    QToolButton:pressed {{
        background-color: {t["accent_subtle"]};
        color: {t["text_accent"]};
    }}

    /* ---- Group Box ---- */
    QGroupBox {{
        font-weight: bold;
        font-size: 10pt;
        border: 1px solid {t["card_border"]};
        border-radius: 10px;
        margin-top: 16px;
        padding: 18px 10px 10px 10px;
        background-color: {t["card_bg"]};
    }}
    QGroupBox::title {{
        subcontrol-origin: margin;
        left: 14px;
        padding: 2px 10px;
        color: {t["text_accent"]};
        background-color: {t["bg_secondary"]};
        border-radius: 5px;
        border: 1px solid {t["card_border"]};
        font-size: 9pt;
    }}

    /* ---- Buttons ---- */
    QPushButton {{
        background-color: {t["btn_default_bg"]};
        border: 1px solid {t["border"]};
        border-radius: 7px;
        padding: 8px 18px;
        color: {t["btn_default_text"]};
        font-weight: 600;
        font-size: 10pt;
    }}
    QPushButton:hover {{
        background-color: {t["btn_default_hover"]};
        border-color: {t["accent"]};
    }}
    QPushButton:pressed {{
        background-color: {t["accent_subtle"]};
        border-color: {t["accent"]};
    }}
    QPushButton:disabled {{
        background-color: {t["bg_secondary"]};
        color: {t["text_muted"]};
        border-color: {t["border"]};
    }}

    /* Primary action button */
    QPushButton#runButton {{
        background-color: {t["btn_success_bg"]};
        color: #ffffff;
        font-weight: bold;
        border: 1px solid {t["btn_success_bg"]};
    }}
    QPushButton#runButton:hover {{
        background-color: {t["btn_success_hover"]};
        border-color: {t["btn_success_hover"]};
    }}
    QPushButton#runButton:disabled {{
        background-color: {t["bg_secondary"]};
        color: {t["text_muted"]};
        border-color: {t["border"]};
    }}

    /* Danger / stop button */
    QPushButton#stopButton {{
        background-color: {t["btn_danger_bg"]};
        color: #ffffff;
        font-weight: bold;
        border: 1px solid {t["btn_danger_bg"]};
    }}
    QPushButton#stopButton:hover {{
        background-color: {t["btn_danger_hover"]};
        border-color: {t["btn_danger_hover"]};
    }}
    QPushButton#stopButton:disabled {{
        background-color: {t["bg_secondary"]};
        color: {t["text_muted"]};
        border-color: {t["border"]};
    }}

    /* Accent button */
    QPushButton#accentButton {{
        background-color: {t["btn_primary_bg"]};
        color: {t["btn_primary_text"]};
        font-weight: bold;
        border: 1px solid {t["btn_primary_bg"]};
    }}
    QPushButton#accentButton:hover {{
        background-color: {t["btn_primary_hover"]};
        border-color: {t["btn_primary_hover"]};
    }}

    /* ---- Scrollbars ---- */
    QScrollBar:vertical {{
        border: none;
        background: {t["scrollbar_bg"]};
        width: 10px;
        margin: 0px;
        border-radius: 5px;
    }}
    QScrollBar::handle:vertical {{
        background: {t["scrollbar_handle"]};
        min-height: 24px;
        border-radius: 5px;
    }}
    QScrollBar::handle:vertical:hover {{
        background: {t["scrollbar_hover"]};
    }}
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {{
        height: 0px;
    }}
    QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {{
        background: none;
    }}
    QScrollBar:horizontal {{
        border: none;
        background: {t["scrollbar_bg"]};
        height: 10px;
        margin: 0px;
        border-radius: 5px;
    }}
    QScrollBar::handle:horizontal {{
        background: {t["scrollbar_handle"]};
        min-width: 24px;
        border-radius: 5px;
    }}
    QScrollBar::handle:horizontal:hover {{
        background: {t["scrollbar_hover"]};
    }}
    QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {{
        width: 0px;
    }}
    QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal {{
        background: none;
    }}

    /* ---- Scroll Area ---- */
    QScrollArea {{
        border: none;
        background-color: transparent;
    }}

    /* ---- List Widget ---- */
    QListWidget {{
        background-color: {t["bg_input"]};
        border: 1px solid {t["border"]};
        border-radius: 8px;
        padding: 4px;
        outline: none;
    }}
    QListWidget::item {{
        padding: 6px 10px;
        border-radius: 5px;
        margin: 1px 0px;
    }}
    QListWidget::item:selected {{
        background-color: {t["accent_subtle"]};
        color: {t["text_accent"]};
        font-weight: bold;
    }}
    QListWidget::item:hover {{
        background-color: {t["bg_surface_hover"]};
    }}

    /* ---- Table View ---- */
    QTableView {{
        background-color: {t["bg_input"]};
        alternate-background-color: {t["bg_secondary"]};
        border: 1px solid {t["border"]};
        border-radius: 8px;
        gridline-color: {t["border"]};
        selection-background-color: {t["accent_subtle"]};
        selection-color: {t["text_accent"]};
        outline: none;
    }}
    QHeaderView {{
        background-color: transparent;
    }}
    QHeaderView::section {{
        background-color: {t["bg_secondary"]};
        color: {t["text_accent"]};
        font-weight: bold;
        padding: 6px 8px;
        border: none;
        border-bottom: 2px solid {t["accent"]};
        border-right: 1px solid {t["border"]};
        font-size: 9pt;
    }}
    QHeaderView::section:last {{
        border-right: none;
    }}

    /* ---- Tab Widget ---- */
    QTabWidget::pane {{
        border: 1px solid {t["tab_border"]};
        border-radius: 8px;
        background-color: {t["bg_surface"]};
        top: -1px;
    }}
    QTabBar {{
        background: transparent;
    }}
    QTabBar::tab {{
        background-color: {t["tab_bg"]};
        color: {t["tab_text"]};
        border: 1px solid {t["tab_border"]};
        border-bottom: none;
        padding: 8px 18px;
        margin-right: 2px;
        border-top-left-radius: 8px;
        border-top-right-radius: 8px;
        font-weight: 500;
        font-size: 9pt;
    }}
    QTabBar::tab:selected {{
        background-color: {t["tab_active_bg"]};
        color: {t["tab_active_text"]};
        font-weight: bold;
        border-bottom: 2px solid {t["accent"]};
    }}
    QTabBar::tab:hover:!selected {{
        background-color: {t["bg_surface_hover"]};
        color: {t["text_primary"]};
    }}

    /* ---- Progress Bar ---- */
    QProgressBar {{
        border: 1px solid {t["border"]};
        border-radius: 6px;
        background-color: {t["progress_bg"]};
        text-align: center;
        color: {t["text_primary"]};
        font-size: 9pt;
        font-weight: bold;
        min-height: 20px;
    }}
    QProgressBar::chunk {{
        background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
            stop:0 {t["accent"]}, stop:1 {t["accent_hover"]});
        border-radius: 5px;
    }}

    /* ---- Spin Boxes ---- */
    QSpinBox, QDoubleSpinBox {{
        background-color: {t["bg_input"]};
        border: 1px solid {t["border"]};
        border-radius: 6px;
        padding: 5px 8px;
        color: {t["text_primary"]};
        font-size: 10pt;
        min-height: 24px;
    }}
    QSpinBox:focus, QDoubleSpinBox:focus {{
        border-color: {t["border_focus"]};
    }}
    QSpinBox::up-button, QDoubleSpinBox::up-button {{
        subcontrol-origin: border;
        subcontrol-position: top right;
        width: 20px;
        border-left: 1px solid {t["border"]};
        border-top-right-radius: 6px;
        background: {t["bg_secondary"]};
    }}
    QSpinBox::down-button, QDoubleSpinBox::down-button {{
        subcontrol-origin: border;
        subcontrol-position: bottom right;
        width: 20px;
        border-left: 1px solid {t["border"]};
        border-bottom-right-radius: 6px;
        background: {t["bg_secondary"]};
    }}
    QSpinBox::up-arrow, QDoubleSpinBox::up-arrow {{
        width: 8px;
        height: 8px;
    }}
    QSpinBox::down-arrow, QDoubleSpinBox::down-arrow {{
        width: 8px;
        height: 8px;
    }}

    /* ---- Combo Box ---- */
    QComboBox {{
        background-color: {t["bg_input"]};
        border: 1px solid {t["border"]};
        border-radius: 6px;
        padding: 5px 10px;
        color: {t["text_primary"]};
        min-height: 24px;
    }}
    QComboBox:focus {{
        border-color: {t["border_focus"]};
    }}
    QComboBox::drop-down {{
        subcontrol-origin: padding;
        subcontrol-position: top right;
        width: 24px;
        border-left: 1px solid {t["border"]};
        border-top-right-radius: 6px;
        border-bottom-right-radius: 6px;
        background: {t["bg_secondary"]};
    }}
    QComboBox QAbstractItemView {{
        background-color: {t["bg_elevated"]};
        border: 1px solid {t["border"]};
        border-radius: 6px;
        selection-background-color: {t["accent_subtle"]};
        selection-color: {t["text_accent"]};
        padding: 4px;
        outline: none;
    }}

    /* ---- Check Box ---- */
    QCheckBox {{
        spacing: 8px;
        color: {t["text_primary"]};
        font-size: 10pt;
    }}
    QCheckBox::indicator {{
        width: 18px;
        height: 18px;
        border: 2px solid {t["border_light"]};
        border-radius: 4px;
        background-color: {t["bg_input"]};
    }}
    QCheckBox::indicator:checked {{
        background-color: {t["accent"]};
        border-color: {t["accent"]};
    }}
    QCheckBox::indicator:hover {{
        border-color: {t["accent"]};
    }}

    /* ---- Line Edit ---- */
    QLineEdit {{
        background-color: {t["bg_input"]};
        border: 1px solid {t["border"]};
        border-radius: 6px;
        padding: 6px 10px;
        color: {t["text_primary"]};
        font-size: 10pt;
        selection-background-color: {t["accent_subtle"]};
    }}
    QLineEdit:focus {{
        border-color: {t["border_focus"]};
    }}

    /* ---- Text Edit (Console) ---- */
    QTextEdit {{
        background-color: {t["bg_input"]};
        border: 1px solid {t["border"]};
        border-radius: 8px;
        padding: 8px;
        color: {t["text_primary"]};
        font-family: 'Cascadia Code', 'Consolas', 'JetBrains Mono', monospace;
        font-size: 9pt;
        selection-background-color: {t["accent_subtle"]};
    }}

    /* ---- Splitter ---- */
    QSplitter::handle {{
        background-color: {t["separator"]};
    }}
    QSplitter::handle:horizontal {{
        width: 2px;
        margin: 0 2px;
    }}
    QSplitter::handle:vertical {{
        height: 2px;
        margin: 2px 0;
    }}
    QSplitter::handle:hover {{
        background-color: {t["accent"]};
    }}

    /* ---- Status Bar ---- */
    QStatusBar {{
        background-color: {t["bg_secondary"]};
        border-top: 1px solid {t["border"]};
        color: {t["text_secondary"]};
        font-size: 9pt;
        padding: 2px 8px;
    }}
    QStatusBar::item {{
        border: none;
    }}

    /* ---- Label ---- */
    QLabel {{
        color: {t["text_primary"]};
        background-color: transparent;
    }}
    QLabel#sectionHeader {{
        font-size: 11pt;
        font-weight: bold;
        color: {t["text_accent"]};
    }}
    QLabel#mutedLabel {{
        color: {t["text_muted"]};
        font-size: 9pt;
    }}
    QLabel#successLabel {{
        color: {t["success"]};
        font-weight: bold;
    }}
    QLabel#errorLabel {{
        color: {t["error"]};
        font-weight: bold;
    }}

    /* ---- Form Layout ---- */
    QFormLayout {{
        spacing: 8px;
    }}

    /* ---- Frames (Cards) ---- */
    QFrame#metricCard {{
        background-color: {t["card_bg"]};
        border: 1px solid {t["card_border"]};
        border-radius: 10px;
    }}
    QFrame#metricCard:hover {{
        border-color: {t["accent"]};
    }}

    /* ---- Central Tabs (Results / Graphs top-level nav) ---- */
    QTabWidget#centralTabs > QTabBar::tab {{
        padding: 10px 28px;
        font-size: 10pt;
        font-weight: bold;
        min-width: 100px;
    }}
    QTabWidget#centralTabs > QTabBar::tab:selected {{
        border-bottom: 3px solid {t["accent"]};
    }}
    """
