// SPDX-License-Identifier: GPL-3.0-only
/* Prism AI fork - full Apple-HIG-flavored dark redesign (ADR-0003).
 * Deterministic: forces Fusion and paints the whole chrome via QSS so the
 * stylesheet engine fully draws every control (radii, pills, cards all work).
 * All values hand-picked; no generated assets. */

#include "ui/themes/PrismAITheme.h"

#include <QObject>
#include <QPalette>

namespace {
// lime accent family (ADR-0002) - tokens.md-style role naming
constexpr const char* kLime      = "#9ed04c"; // accent, prominent fill
constexpr const char* kLimeHover = "#b2de6d"; // hover on accent fill
constexpr const char* kOnLime    = "#131708"; // text/icons on lime (> 4.5:1)

// Apple dark grouped-background roles translated to desktop neutrals
constexpr const char* kWindow   = "#111216"; // systemGroupedBackground role
constexpr const char* kChrome   = "#16181d"; // toolbars / menubar / statusbar
constexpr const char* kCell     = "#1b1d23"; // secondarySystemGrouped (fields, cards)
constexpr const char* kAlt      = "#15171c"; // alternate rows
constexpr const char* kBorder   = "#262a31"; // separator / outline
constexpr const char* kHover    = "#1f2229"; // hover fill
constexpr const char* kPressed  = "#14161b"; // pressed fill
constexpr const char* kText     = "#eceef2"; // label
constexpr const char* kTextDim  = "#9aa0a9"; // secondaryLabel
constexpr const char* kSelBg    = "#2c3b1e"; // selected row (lime-tinted cell)
constexpr const char* kSelTx    = "#dcf3aa"; // selected row text
}  // namespace

QString PrismAITheme::id()
{
    return "prism-ai";
}

QString PrismAITheme::name()
{
    return QString("Prism AI");
}

QString PrismAITheme::tooltip()
{
    return QObject::tr("Prism AI dark theme - grouped backgrounds, lime accent, rounded chrome");
}

QString PrismAITheme::qtTheme()
{
    // Deterministic: always Fusion. The full stylesheet paints every control,
    // so system GTK/Breeze variance can never revert the redesign to stock look.
    return QStringLiteral("Fusion");
}

QPalette PrismAITheme::colorScheme()
{
    QPalette p;
    p.setColor(QPalette::Window, QColor(0x11, 0x12, 0x16));
    p.setColor(QPalette::WindowText, QColor(kText));
    p.setColor(QPalette::Base, QColor(kCell));
    p.setColor(QPalette::AlternateBase, QColor(kAlt));
    p.setColor(QPalette::ToolTipBase, QColor("#1f222a"));
    p.setColor(QPalette::ToolTipText, QColor(kText));
    p.setColor(QPalette::Text, QColor(kText));
    p.setColor(QPalette::Button, QColor("#1d2026"));
    p.setColor(QPalette::ButtonText, QColor(kText));
    p.setColor(QPalette::BrightText, QColor("#ff6b6b"));
    p.setColor(QPalette::Link, QColor(kLime));
    p.setColor(QPalette::Highlight, QColor("#3d5220"));
    p.setColor(QPalette::HighlightedText, QColor("#e2f5c0"));
    p.setColor(QPalette::PlaceholderText, QColor("#858b96"));
    return fadeInactive(p, fadeAmount(), fadeColor());
}

QString PrismAITheme::appStyleSheet()
{
    return QStringLiteral(
        /* ---- surfaces ---- */
        "QMainWindow, QDialog { background: %1; }"
        "QToolTip { background: #1f222a; color: %3; border: 1px solid #343a44;"
        " border-radius: 6px; padding: 6px 10px; }"

        /* ---- toolbar / menubar / statusbar: quiet chrome (HIG toolbars) ---- */
        "QToolBar { background: %2; border: none; border-bottom: 1px solid %5; padding: 5px 8px; spacing: 6px; }"
        "QToolButton { background: transparent; border: none; border-radius: 8px;"
        " padding: 6px 10px; color: %4; font-weight: 500; }"
        "QToolButton:hover { background: %7; }"
        "QToolButton:pressed { background: %6; }"
        "QToolButton:checked { background: %9; color: %10; }"
        "QToolButton[prismProminent=\"true\"] { background: %8; color: %13; font-weight: 700; }"
        "QToolButton[prismProminent=\"true\"]:hover { background: %14; }"
        "QMenuBar { background: %2; border-bottom: 1px solid %5; padding: 2px 6px; }"
        "QMenuBar::item { background: transparent; padding: 5px 10px; border-radius: 6px; color: %4; }"
        "QMenuBar::item:selected { background: %7; color: %3; }"
        "QStatusBar { background: %2; border-top: 1px solid %5; color: %4; padding: 2px 10px; }"

        /* ---- buttons: quiet defaults, one prominent lime action (HIG buttons) ---- */
        "QPushButton { background: #1d2026; color: %3; border: 1px solid %5;"
        " border-radius: 8px; padding: 7px 16px; min-height: 20px; font-weight: 500; }"
        "QPushButton:hover { background: %7; border-color: #3a404b; }"
        "QPushButton:pressed { background: %6; }"
        "QPushButton:disabled { color: #5c626c; background: #17191e; border-color: #20242b; }"
        "QPushButton:default, QPushButton[prismProminent=\"true\"] { background: %8; color: %13;"
        " border: none; font-weight: 700; border-radius: 10px; padding: 8px 22px; }"
        "QPushButton:default:hover, QPushButton[prismProminent=\"true\"]:hover { background: %14; }"
        "QPushButton:default:pressed, QPushButton[prismProminent=\"true\"]:pressed { background: #86b93e; }"

        /* ---- fields: rounded cells with lime focus ring ---- */
        "QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox {"
        " background: %12; border: 1px solid %5; border-radius: 8px; padding: 6px 10px;"
        " selection-background-color: #46602a; selection-color: %10; }"
        "QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border: 1px solid %8; }"
        "QLineEdit:disabled, QComboBox:disabled { color: #5c626c; background: #17191e; }"
        "QComboBox QAbstractItemView { background: %12; border: 1px solid %5;"
        " border-radius: 8px; selection-background-color: %9; selection-color: %10;"
        " padding: 4px; outline: none; }"

        /* ---- lists / trees: card rows, lime-tinted selection ---- */
        "QListWidget, QListView, QTreeView, QTableView { background: %1; border: none; outline: none; }"
        "QListView::item, QListWidget::item { border-radius: 8px; padding: 6px 10px;"
        " margin: 1px 4px; color: %3; }"
        "QListView::item:hover, QListWidget::item:hover { background: %7; }"
        "QListView::item:selected, QListWidget::item:selected,"
        " QTreeView::item:selected { background: %9; color: %10; }"
        "QTreeView::item { border-radius: 6px; padding: 4px 8px; }"
        "QHeaderView::section { background: %2; color: %4; border: none;"
        " padding: 6px 10px; font-weight: 600; }"

        /* ---- tabs: lime underline, no boxes ---- */
        "QTabWidget::pane { border: none; background: %1; }"
        "QTabBar::tab { background: transparent; color: %4; padding: 8px 16px;"
        " border: none; border-bottom: 2px solid transparent; font-weight: 500; }"
        "QTabBar::tab:selected { color: %3; border-bottom: 2px solid %8; font-weight: 600; }"
        "QTabBar::tab:hover:!selected { color: %3; }"

        /* ---- scrollbars: thin, arrowless, rounded ---- */
        "QScrollBar:vertical { background: transparent; width: 8px; margin: 2px; }"
        "QScrollBar::handle:vertical { background: #31363f; border-radius: 4px; min-height: 30px; }"
        "QScrollBar::handle:vertical:hover { background: #3d434e; }"
        "QScrollBar:horizontal { background: transparent; height: 8px; margin: 2px; }"
        "QScrollBar::handle:horizontal { background: #31363f; border-radius: 4px; min-width: 30px; }"
        "QScrollBar::handle:horizontal:hover { background: #3d434e; }"
        "QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }"
        "QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }"

        /* ---- groups / splitters / progress ---- */
        "QGroupBox { border: 1px solid %5; border-radius: 10px; margin-top: 12px; padding-top: 6px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; color: %4; font-weight: 600; }"
        "QSplitter::handle { background: %5; }"
        "QProgressBar { background: %12; border: none; border-radius: 6px; min-height: 8px;"
        " text-align: center; color: %4; }"
        "QProgressBar::chunk { background: %8; border-radius: 6px; }"

        /* ---- checkboxes / radios: rounded lime checks ---- */
        "QCheckBox::indicator, QRadioButton::indicator { width: 16px; height: 16px;"
        " border: 1px solid #3a404b; background: %12; }"
        "QCheckBox::indicator { border-radius: 5px; }"
        "QRadioButton::indicator { border-radius: 9px; }"
        "QCheckBox::indicator:hover, QRadioButton::indicator:hover { border-color: %8; }"
        "QCheckBox::indicator:checked, QRadioButton::indicator:checked {"
        " background: %8; border-color: %8; image: none; }"

        /* ---- dialogs breathe (HIG spacing) ---- */
        "QDialog QLabel { font-size: 13px; }"
        "QDialogButtonBox QPushButton { min-width: 84px; }"
        "QPlainTextEdit { font-size: 13px; }")
        .arg(QString(kWindow), QString(kChrome), QString(kText), QString(kTextDim),
             QString(kBorder), QString(kPressed), QString(kHover), QString(kLime),
             QString(kSelBg), QString(kSelTx), QString(kCell), QString(kOnLime),
             QString(kLimeHover));
}

QString PrismAITheme::higSheet()
{
    return QString();
}
