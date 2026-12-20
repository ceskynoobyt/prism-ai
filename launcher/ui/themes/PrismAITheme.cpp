// SPDX-License-Identifier: GPL-3.0-only
/* Prism AI fork - theme implementation. All values hand-picked; no generated assets. */

#include "ui/themes/PrismAITheme.h"

#include <QObject>
#include <QApplication>
#include <QStyleFactory>

namespace {
// lime accent family (ADR-0002)
constexpr int kLimeR = 158, kLimeG = 208, kLimeB = 76;    // #9ed04c primary
constexpr int kLimeDeepR = 104, kLimeDeepG = 159, kLimeDeepB = 56;  // #689f38 pressed/outline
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
    return QObject::tr("Prism AI default theme — calm machine-panel chrome with a lime accent");
}

QString PrismAITheme::qtTheme()
{
    // Use the system's native Qt style if available (GTK/Breeze/KDE), fall back to Fusion.
    // This lets the platform theme plugin (libqgtk3.so etc.) actually render our QSS.
    const auto keys = QStyleFactory::keys();
    if (keys.contains("gtk3")) return "gtk3";
    if (keys.contains("breeze")) return "breeze";
    if (keys.contains("kvantum")) return "kvantum";
    if (QApplication::style()) return QApplication::style()->objectName();
    return "Fusion";
}

QPalette PrismAITheme::colorScheme()
{
    // dark-first, calm neutrals; accent reserved for interactive state
    QPalette p;
    p.setColor(QPalette::Window, QColor(32, 34, 37));
    p.setColor(QPalette::WindowText, QColor(232, 234, 237));
    p.setColor(QPalette::Base, QColor(24, 25, 28));
    p.setColor(QPalette::AlternateBase, QColor(38, 40, 44));
    p.setColor(QPalette::ToolTipBase, QColor(38, 40, 44));
    p.setColor(QPalette::ToolTipText, QColor(232, 234, 237));
    p.setColor(QPalette::Text, QColor(232, 234, 237));
    p.setColor(QPalette::Button, QColor(40, 42, 46));
    p.setColor(QPalette::ButtonText, QColor(232, 234, 237));
    p.setColor(QPalette::BrightText, QColor(255, 90, 90));
    p.setColor(QPalette::Link, QColor(kLimeR, kLimeG, kLimeB));
    p.setColor(QPalette::Highlight, QColor(kLimeDeepR, kLimeDeepG, kLimeDeepB));
    p.setColor(QPalette::HighlightedText, QColor(12, 14, 16));
    p.setColor(QPalette::PlaceholderText, QColor(130, 134, 140));
    return fadeInactive(p, fadeAmount(), fadeColor());
}

QString PrismAITheme::appStyleSheet()
{
    // Fusion-compatible QSS: no rgba/border-radius (Fusion silently drops those).
    // Solid lime accents + padding/spacing only. Richness via palette, not CSS tricks.
    const QString lime = QString("rgb(%1,%2,%3)").arg(kLimeR).arg(kLimeG).arg(kLimeB);
    const QString limeDeep = QString("rgb(%1,%2,%3)").arg(kLimeDeepR).arg(kLimeDeepG).arg(kLimeDeepB);
    return QStringLiteral(
        "QToolBar { border: none; padding: 4px 6px; }"
        "QToolButton { padding: 5px 9px; }"
        "QPushButton { padding: 6px 14px; }"
        "QPushButton:default { background: %1; color: rgb(12,14,16); font-weight: 600; }"
        "QPushButton:default:hover { background: %2; }"
        "QLineEdit, QComboBox, QSpinBox { padding: 5px 8px; selection-background-color: %1;"
        " selection-color: rgb(12,14,16); }"
        "QListWidget::item:selected, QTreeView::item:selected { background: %2; color: rgb(232,234,237); }"
        "QMenuBar { padding: 2px; }"
        "QStatusBar { border: none; padding: 3px 8px; color: rgb(150,154,160); }"
        /* HIG pass: calm type scale + dialog breathing room (ADR-0003) */
        "QDialog QLabel { font-size: 13px; }"
        "QDialog QPushButton { min-height: 26px; }"
        "QPlainTextEdit { font-size: 14px; }"
        "QListWidget { padding: 4px; }")
        .arg(lime, limeDeep);
}

QString PrismAITheme::higSheet()
{
    // reserved for the full HIG pass (big type scale, dialog spacing); currently unused
    return QString();
}
