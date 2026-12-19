// SPDX-License-Identifier: GPL-3.0-only
/* Prism AI fork - searchable in-app audit log viewer (ADR-0008). */

#pragma once

#include <QDialog>

class QLineEdit;
class QListWidget;

namespace Ai {

class AuditLogViewer : public QDialog
{
    Q_OBJECT
   public:
    explicit AuditLogViewer(QWidget* parent = nullptr);

   private slots:
    void onFilterChanged(const QString& text);
    void reload();

   private:
    QLineEdit* m_search = nullptr;
    QListWidget* m_list = nullptr;
};

}  // namespace Ai
