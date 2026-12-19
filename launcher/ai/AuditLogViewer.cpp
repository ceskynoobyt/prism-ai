// SPDX-License-Identifier: GPL-3.0-only
/* Prism AI fork - audit log viewer implementation. */

#include "ai/AuditLogViewer.h"

#include "Application.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QLineEdit>
#include <QFile>
#include <QListWidget>
#include <QTextStream>
#include <QVBoxLayout>

namespace Ai {

AuditLogViewer::AuditLogViewer(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("AI Audit Log"));
    resize(720, 480);

    auto* layout = new QVBoxLayout(this);
    auto* topRow = new QHBoxLayout();
    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("Search tool calls, instances, outcomes…"));
    auto* refreshBtn = new QPushButton(tr("Refresh"), this);
    topRow->addWidget(m_search, 1);
    topRow->addWidget(refreshBtn);
    layout->addLayout(topRow);

    m_list = new QListWidget(this);
    layout->addWidget(m_list, 1);

    auto* hint = new QLabel(tr("Every AI/MCP tool call is appended to logs/ai_audit.log"), this);
    hint->setStyleSheet("color:#888;");
    layout->addWidget(hint);

    connect(m_search, &QLineEdit::textChanged, this, &AuditLogViewer::onFilterChanged);
    connect(refreshBtn, &QPushButton::clicked, this, &AuditLogViewer::reload);
    reload();
}

void AuditLogViewer::reload()
{
    onFilterChanged(m_search->text());
}

void AuditLogViewer::onFilterChanged(const QString& text)
{
    m_list->clear();
    QFile file(APPLICATION->dataRoot() + "/logs/ai_audit.log");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        auto* item = new QListWidgetItem(tr("No audit log yet — tool calls will appear here."));
        item->setFlags(Qt::ItemIsEnabled);
        m_list->addItem(item);
        return;
    }
    const QString needle = text.trimmed();
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (needle.isEmpty() || line.contains(needle, Qt::CaseInsensitive)) {
            auto* item = new QListWidgetItem(line);
            item->setForeground(QColor(0xaa, 0xaa, 0xaa));
            m_list->addItem(item);
        }
    }
}

}  // namespace Ai
