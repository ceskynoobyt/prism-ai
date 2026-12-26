// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism AI fork - docked assistant panel (ADR-0004).
 *
 * Right-docked, resizable side panel of MainWindow with token streaming,
 * per-instance history (ADR-0009), slash commands (ADR-0022), effort slider
 * and preference toggles (ADR-0025), capability/vision probes (ADR-0020) and
 * inline confirm cards for destructive tools (ADR-0005).
 */

#pragma once

#include <QDockWidget>
#include <QJsonObject>
#include <QJsonArray>
#include <QList>
#include <QMap>

class QListWidget;
class QLineEdit;
class QPushButton;
class QLabel;
class QToolButton;
class QNetworkReply;

namespace Ai {

class SadSteveWidget;

class AiChatPanel : public QDockWidget
{
    Q_OBJECT
   public:
    explicit AiChatPanel(QWidget* parent = nullptr);

    /// Switch the conversation context instance (loads its saved history).
    void setContextInstance(const QString& name);
    QString contextInstance() const { return m_context; }

    /// Entry point for the crash card's "Ask AI about this crash" button.
    void askAboutCrash(const QString& crashText);

   public slots:
    void onSendClicked();

   signals:
    /// Emitted when a destructive tool wants confirmation; carries tool name + pending call id.
    void confirmRequested(const QString& toolName, const QString& toolCallId);

   private slots:
    void handleReply();
    void refreshMcpStatus();

   private:
    struct PendingConfirm {
        QString toolCallId;
        QString toolName;
        QJsonObject args;
    };

    void appendMessage(const QString& who, const QString& text);
    void appendSystemCard(const QString& title, const QString& body, bool isError = false);
    void renderStreamBubble();
    void setStatus(const QString& status);
    void setUiEnabled(bool enabled);
    void sendRequest();
    void finishFromAccumulated();
    void finishFailed(const QString& message);
    static bool isDestructive(const QString& toolName) { return toolName == "delete_mod"; }
    void loadHistory();
    void saveHistory();
    QString buildSystemPrompt() const;
    bool runSlashCommand(const QString& text);
    void probeCapability();

    QListWidget* m_log = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLineEdit* m_input = nullptr;
    QPushButton* m_sendButton = nullptr;
    QToolButton* m_settingsButton = nullptr;

    QList<QJsonObject> m_history;
    SadSteveWidget* m_emptyState = nullptr;
    QString m_context;  // current instance name ("" = none)
    bool m_busy = false;
    int m_rounds = 0;

    // streaming state
    QString m_streamBuffer;
    int m_streamStartHtmlLength = 0;
    QString m_reasoningBuffer;
    bool m_streamIsReasoning = false;

    // SSE delta accumulators for the in-flight request (ADR-0004 streaming)
    QString m_accumulatedContent;
    QJsonArray m_accumulatedToolCalls;
    QMap<QString, QJsonObject> m_toolCallParts;  // index -> {id,name,arguments fragment}

    PendingConfirm m_pendingConfirm;
};

}  // namespace Ai
