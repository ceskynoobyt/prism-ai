// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism Launcher AI fork - in-launcher AI assistant chatbox.
 *
 * Talks to any OpenAI-compatible /chat/completions endpoint with function
 * calling enabled and executes tool calls locally through the shared AiTools
 * layer (same tools the embedded MCP server exposes).
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 */

#pragma once

#include <QDialog>
#include <QJsonObject>
#include <QList>

class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QTextBrowser;
class QNetworkReply;

namespace Ai {

class AiChatDialog : public QDialog {
    Q_OBJECT
   public:
    explicit AiChatDialog(QWidget* parent = nullptr);

   private slots:
    void onSendClicked();
    void onSettingsClicked();

   private:
    void appendMessage(const QString& who, const QString& text);
    void setStatus(const QString& status);
    void setUiEnabled(bool enabled);
    void finishBusy(const QString& notice = QString());
    void sendRequest();
    void handleReply();
    void refreshMcpStatus();
    QString buildSystemPrompt() const;

    QTextBrowser* m_log = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLineEdit* m_input = nullptr;
    QPushButton* m_sendButton = nullptr;
    QToolButton* m_settingsButton = nullptr;

    QList<QJsonObject> m_history;  // OpenAI-style messages (user / assistant / tool)
    bool m_busy = false;
    int m_toolRounds = 0;
};

}  // namespace Ai
