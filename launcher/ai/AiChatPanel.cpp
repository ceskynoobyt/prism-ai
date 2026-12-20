// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism AI fork - docked assistant panel implementation.
 */

#include "ai/AiChatPanel.h"

#include "Application.h"
#include "InstanceList.h"
#include "ai/AiTools.h"
#include "ai/McpServer.h"
#include "ai/SadSteve.h"
#include "minecraft/MinecraftInstance.h"
#include "settings/SettingsObject.h"

#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkReply>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSettings>
#include <QSlider>
#include <QTextStream>
#include <QToolButton>
#include <QVBoxLayout>

namespace Ai {

AiChatPanel::AiChatPanel(QWidget* parent) : QDockWidget(parent)
{
    setWindowTitle(tr("AI Assistant"));
    setObjectName(QStringLiteral("aiChatPanel"));
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);

    auto* container = new QWidget(this);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(8, 8, 8, 8);

    m_log = new QPlainTextEdit(container);
    m_log->setReadOnly(true);
    m_log->setFrameStyle(QFrame::NoFrame);
    layout->addWidget(m_log, 1);

    m_statusLabel = new QLabel(container);
    layout->addWidget(m_statusLabel);

    auto* inputRow = new QHBoxLayout();
    m_input = new QLineEdit(container);
    m_input->setPlaceholderText(tr("Ask me about mods, or type / for commands"));
    m_sendButton = new QPushButton(tr("Send"), container);
    m_sendButton->setProperty("prismProminent", true); // HIG: prominent action for this surface
    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(m_sendButton);
    layout->addLayout(inputRow);

    auto* bottomRow = new QHBoxLayout();
    m_settingsButton = new QToolButton(container);
    m_settingsButton->setText(tr("⚙ AI settings"));
    m_settingsButton->setAutoRaise(true);
    bottomRow->addWidget(m_settingsButton);
    bottomRow->addStretch();
    layout->addLayout(bottomRow);

    setWidget(container);

    connect(m_sendButton, &QPushButton::clicked, this, &AiChatPanel::onSendClicked);
    connect(m_input, &QLineEdit::returnPressed, this, &AiChatPanel::onSendClicked);

    refreshMcpStatus();
}

void AiChatPanel::appendMessage(const QString& who, const QString& text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }
    QString label;
    QColor color;
    if (who == "user") {
        label = tr("You");
        color = QColor(0x2e, 0x7d, 0x32);
    } else if (who == "ai") {
        label = tr("Assistant");
        color = QColor(0x15, 0x65, 0xc0);
    } else {
        label = tr("System");
        color = QColor(0x9e, 0x9e, 0x9e);
    }
    m_log->appendHtml(QString("<div style='margin:6px 2px;'><b style='color:%1;'>%2:</b> <span>%3</span></div>")
                          .arg(color.name(), label.toHtmlEscaped(), text.toHtmlEscaped().replace("\n", "<br/>")));
}

void AiChatPanel::appendSystemCard(const QString& title, const QString& body, bool isError)
{
    // rich inline card: quiet chrome, accent strip carries the state (ADR-0005)
    const QString accent = isError ? "#c0392b" : "#7cb342";  // lime-family success accent
    m_log->appendHtml(QString(
                          "<div style='margin:6px 2px; border-left:3px solid %1; background:rgba(127,127,127,0.08);"
                          "padding:6px 10px; border-radius:4px;'><b>%2</b><div style='color:#aaa;'>%3</div></div>")
                          .arg(accent, title.toHtmlEscaped(), body.toHtmlEscaped().replace("\n", "<br/>")));
}

void AiChatPanel::setStatus(const QString& status)
{
    m_statusLabel->setText(status);
}

void AiChatPanel::setUiEnabled(bool enabled)
{
    m_input->setEnabled(enabled);
    m_sendButton->setEnabled(enabled);
    if (enabled) {
        m_input->setFocus();
    }
}

void AiChatPanel::setContextInstance(const QString& name)
{
    if (name == m_context) {
        return;
    }
    m_context = name;
    loadHistory();
}

static QString contextKey(const QString& name)
{
    QString key = name.trimmed().isEmpty() ? QStringLiteral("global") : name;
    // sanitize to a safe filename
    static const QRegularExpression bad(R"([^A-Za-z0-9_.-])");
    return QString(key).replace(bad, "_");
}

void AiChatPanel::loadHistory()
{
    m_history.clear();
    const QString path = APPLICATION->dataRoot() + "/ai_conversations/" + contextKey(m_context) + ".json";
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        if (doc.isArray()) {
            m_history.clear();
            for (const auto& v : doc.array()) {
                m_history.append(v.toObject());
            }
        }
    }
    auto* list = APPLICATION->instances();
    if (!list || list->count() == 0) {
        // ADR-0017: big sad face empty state
        m_emptyState = new SadSteveWidget(this);
        layout()->replaceWidget(m_log, m_emptyState);
        m_log->hide();
        return;
    }
    if (m_emptyState) {
        layout()->replaceWidget(m_emptyState, m_log);
        m_emptyState->deleteLater();
        m_emptyState = nullptr;
        m_log->show();
    }
    m_log->clear();
    appendMessage("system", tr("Conversation for %1.").arg(m_context.isEmpty() ? tr("launcher (no instance)") : m_context));
    if (m_history.isEmpty()) {
        appendMessage("ai", tr("Hey! I can search Modrinth/CurseForge, install mods, enable/disable or remove them, "
                               "import local files and create instances from modpacks. Try: \u201cinstall sodium\u201d"));
    } else {
        // replay saved messages compactly
        for (const auto& msg : m_history) {
            const QString role = msg.value("role").toString();
            if (role == "user") {
                appendMessage("user", msg.value("content").toString());
            } else if (role == "assistant" && !msg.value("tool_calls").isArray()) {
                appendMessage("ai", msg.value("content").toString());
            }
        }
    }
}

void AiChatPanel::saveHistory()
{
    const QString path = APPLICATION->dataRoot() + "/ai_conversations/" + contextKey(m_context) + ".json";
    QFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        QJsonArray arr;
        for (const auto& msg : m_history) {
            arr.append(msg);
        }
        file.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
    }
}

QString AiChatPanel::buildSystemPrompt() const
{
    QString prompt = tr(
        "You are the built-in assistant inside Prism AI, a Minecraft launcher fork. You manage the user's instances and "
        "mods through tools. Rules: use tools for every real action - never invent results. If several instances exist "
        "and the user did not name one, ask which instance to use. Confirm with the user before deleting anything. "
        "Keep answers short and friendly.");

    if (!m_context.isEmpty()) {
        auto* list = APPLICATION->instances();
        for (int i = 0; i < list->count(); ++i) {
            if (list->at(i) && list->at(i)->name() == m_context) {
                prompt += tr("\nCurrent instance context: %1.").arg(m_context);
                break;
            }
        }
    }

    QStringList prefs;
    if (APPLICATION->settings()->get("AiPreferModrinth").toBool()) {
        prefs << tr("prefer Modrinth as the catalog provider");
    }
    if (APPLICATION->settings()->get("AiAlwaysConfirmInstalls").toBool()) {
        prefs << tr("always list candidate versions and ask before installing");
    }
    if (!prefs.isEmpty()) {
        prompt += "\nUser preferences: " + prefs.join("; ") + ".";
    }

    const int effort = APPLICATION->settings()->get("AiEffort").toInt();
    if (effort >= 66) {
        prompt += tr("\nEffort is high: double-check loader/Minecraft compatibility, explain caveats, verify before acting.");
    } else if (effort <= 33) {
        prompt += tr("\nEffort is low: be quick and concise; skip extra explanation unless something fails.");
    }
    return prompt;
}

bool AiChatPanel::runSlashCommand(const QString& text)
{
    const auto parts = text.mid(1).split(' ', Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        return false;
    }
    const QString cmd = parts.first().toLower();
    if (cmd == "clear") {
        m_history.clear();
        saveHistory();
        m_log->clear();
        appendMessage("system", tr("Conversation cleared."));
        return true;
    }
    if (cmd == "help") {
        appendMessage("system",
                      tr("Commands: /clear (wipe conversation) · /instance <name> (switch context) · "
                         "/effort <0-100> · /models (list endpoint models)"));
        return true;
    }
    if (cmd == "instance") {
        if (parts.size() < 2) {
            appendMessage("system", tr("Usage: /instance <name>"));
            return true;
        }
        const QString name = parts.mid(1).join(' ');
        setContextInstance(name);
        appendMessage("system", tr("Context switched to %1.").arg(name));
        return true;
    }
    if (cmd == "effort") {
        if (parts.size() < 2) {
            appendMessage("system", tr("Usage: /effort <0-100> (current: %1)").arg(APPLICATION->settings()->get("AiEffort").toInt()));
            return true;
        }
        const int v = qBound(0, parts.at(1).toInt(), 100);
        APPLICATION->settings()->set("AiEffort", v);
        appendMessage("system", tr("Effort set to %1.").arg(v));
        return true;
    }
    if (cmd == "models") {
        const QString baseUrl = APPLICATION->settings()->get("AiApiBaseUrl").toString().trimmed();
        QNetworkRequest req(QUrl(baseUrl + "/models"));
        const QString key = APPLICATION->settings()->get("AiApiKey").toString();
        if (!key.isEmpty()) {
            req.setRawHeader("Authorization", "Bearer " + key.toUtf8());
        }
        auto* reply = APPLICATION->network()->get(req);
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            QStringList models;
            for (const auto& v : doc.object().value("data").toArray()) {
                models << v.toObject().value("id").toString();
            }
            if (models.isEmpty()) {
                appendMessage("system", tr("Endpoint reported no models (or doesn't support /models)."));
                return;
            }
            appendMessage("system", tr("Available models:\n%1").arg(models.join("\n")));
        });
        return true;
    }
    appendMessage("system", tr("Unknown command. Type /help for the list."));
    return true;
}

void AiChatPanel::onSendClicked()
{
    if (m_busy) {
        return;
    }
    const QString text = m_input->text().trimmed();
    if (text.isEmpty()) {
        return;
    }
    m_input->clear();

    if (text.startsWith('/')) {
        runSlashCommand(text);
        return;
    }

    appendMessage("user", text);
    QJsonObject message;
    message.insert("role", "user");
    message.insert("content", text);
    m_history.append(message);
    saveHistory();

    m_rounds = 0;
    m_busy = true;
    sendRequest();
}

void AiChatPanel::askAboutCrash(const QString& crashText)
{
    m_input->setText(tr("My instance crashed. Can you look at this and tell me how to fix it?\n\n```\n%1\n```")
                         .arg(crashText.left(4000)));
    onSendClicked();
}

void AiChatPanel::sendRequest()
{
    const QString baseUrl = APPLICATION->settings()->get("AiApiBaseUrl").toString().trimmed();
    const QString model = APPLICATION->settings()->get("AiModel").toString().trimmed();
    const QString apiKey = APPLICATION->settings()->get("AiApiKey").toString();
    QString url = baseUrl;
    while (url.endsWith('/')) {
        url.chop(1);
    }
    if (url.isEmpty() || model.isEmpty()) {
        m_busy = false;
        setUiEnabled(true);
        setStatus(tr("⚪ Configure your AI endpoint in ⚙ AI settings first"));
        appendMessage("system", tr("Open ⚙ AI settings and set the API base URL and model name."));
        return;
    }

    QJsonObject body;
    body.insert("model", model);
    QJsonArray messages;
    messages.append(QJsonObject{{"role", "system"}, {"content", buildSystemPrompt()}});
    for (const auto& msg : m_history) {
        messages.append(msg);
    }
    // keep context bounded: system + last 40 messages
    if (messages.size() > 41) {
        QJsonArray trimmed;
        trimmed.append(messages.first());
        for (int i = messages.size() - 40; i < messages.size(); ++i) {
            trimmed.append(messages[i]);
        }
        messages = trimmed;
    }
    body.insert("messages", messages);
    QJsonArray tools;
    for (const auto& schema : AiTools::openAiToolSchemas()) {
        tools.append(schema);
    }
    body.insert("tools", tools);
    body.insert("tool_choice", "auto");
    body.insert("stream", true);

    QNetworkRequest request(QUrl(url + "/chat/completions"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "text/event-stream");
    if (!apiKey.isEmpty()) {
        request.setRawHeader("Authorization", "Bearer " + apiKey.toUtf8());
    }
    request.setHeader(QNetworkRequest::UserAgentHeader, APPLICATION->getUserAgent());

    setStatus(tr("Thinking…"));
    setUiEnabled(false);
    m_streamBuffer.clear();
    m_reasoningBuffer.clear();
    m_streamIsReasoning = false;
    m_accumulatedContent.clear();
    m_accumulatedToolCalls = QJsonArray();
    m_toolCallParts.clear();

    QNetworkReply* reply = APPLICATION->network()->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::readyRead, this, [this, reply]() {
        const QByteArray chunk = reply->readAll();
        m_streamBuffer += QString::fromUtf8(chunk);
        // process complete SSE lines only; leftovers stay buffered
        int nl;
        while ((nl = m_streamBuffer.indexOf('\n')) >= 0) {
            const QString line = m_streamBuffer.left(nl).trimmed();
            m_streamBuffer = m_streamBuffer.mid(nl + 1);
            if (!line.startsWith("data:")) {
                continue;
            }
            const QString payload = line.mid(5).trimmed();
            if (payload == "[DONE]") {
                continue;
            }
            const auto choicesArr = QJsonDocument::fromJson(payload.toUtf8()).object().value("choices").toArray();
            const QJsonObject delta =
                choicesArr.isEmpty() ? QJsonObject() : choicesArr.first().toObject().value("delta").toObject();
            // OpenAI-style reasoning channels are optional; show them dimmed when present
            if (delta.contains("reasoning") || delta.contains("reasoning_content")) {
                const QString r = delta.contains("reasoning") ? delta.value("reasoning").toString()
                                                              : delta.value("reasoning_content").toString();
                if (!r.isEmpty()) {
                    m_reasoningBuffer += r;
                    m_log->appendPlainText("[thinking] " + r);
                }
                continue;
            }
            const QString content = delta.value("content").toString();
            if (!content.isEmpty()) {
                m_accumulatedContent += content;
                m_log->appendPlainText(content);  // token-by-token display (ADR-0004)
            }
            for (const auto& tcValue : delta.value("tool_calls").toArray()) {
                const QJsonObject tc = tcValue.toObject();
                const QString idxKey = tc.contains("index") ? QString::number(tc.value("index").toInt()) : QString();
                QJsonObject acc = m_toolCallParts.value(idxKey);
                if (tc.contains("id")) {
                    acc.insert("id", tc.value("id"));
                }
                const QJsonObject fnDelta = tc.value("function").toObject();
                QJsonObject accFn = acc.value("function").toObject();
                if (fnDelta.contains("name")) {
                    accFn.insert("name", fnDelta.value("name"));
                }
                accFn.insert("arguments", accFn.value("arguments").toString() + fnDelta.value("arguments").toString());
                acc.insert("function", accFn);
                m_toolCallParts.insert(idxKey, acc);
            }
        }
    });
    connect(reply, &QNetworkReply::finished, this, &AiChatPanel::handleReply);
}

void AiChatPanel::handleReply()
{
    auto* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        return;
    }
    const QByteArray rest = reply->readAll();
    if (!rest.isEmpty()) {
        m_streamBuffer += QString::fromUtf8(rest);
    }
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QString errorString = reply->errorString();
    const bool failed = reply->error() != QNetworkReply::NoError;

    // flush any final buffered SSE line
    if (m_streamBuffer.contains("data:")) {
        const QString payload = m_streamBuffer.section("data:", -1).trimmed();
        const auto choicesArr = QJsonDocument::fromJson(payload.toUtf8()).object().value("choices").toArray();
        const QJsonObject delta =
            choicesArr.isEmpty() ? QJsonObject() : choicesArr.first().toObject().value("delta").toObject();
        if (!failed && !delta.value("content").toString().isEmpty()) {
            m_log->appendPlainText(delta.value("content").toString());
        }
    }

    reply->deleteLater();

    if (failed) {
        finishFailed(tr("AI request failed (%1): %2")
                         .arg(httpStatus > 0 ? QString::number(httpStatus) : errorString, errorString));
        return;
    }

    // The assistant message is reconstructed from the SSE delta accumulators filled in sendRequest().
    finishFromAccumulated();
}

void AiChatPanel::finishFailed(const QString& message)
{
    m_busy = false;
    setUiEnabled(true);
    setStatus(QString());
    appendSystemCard(tr("Request failed"), message, true);
}

void AiChatPanel::finishFromAccumulated()
{
    // assemble streamed tool_calls: parse each accumulated arguments fragment once
    if (!m_toolCallParts.isEmpty()) {
        QList<int> idxs;
        for (const auto& key : m_toolCallParts.keys()) {
            idxs.append(key.toInt());
        }
        std::sort(idxs.begin(), idxs.end());
        for (const int idx : idxs) {
            QJsonObject acc = m_toolCallParts.value(QString::number(idx));
            const QString argsStr = acc.value("function").toObject().value("arguments").toString();
            QJsonObject parsedArgs;
            if (!argsStr.trimmed().isEmpty()) {
                const QJsonDocument argsDoc = QJsonDocument::fromJson(argsStr.toUtf8());
                if (argsDoc.isObject()) {
                    parsedArgs = argsDoc.object();
                }
            }
            QJsonObject fn;
            fn.insert("name", acc.value("function").toObject().value("name"));
            fn.insert("arguments", QString::fromUtf8(QJsonDocument(parsedArgs).toJson(QJsonDocument::Compact)));
            acc.insert("type", "function");
            acc.insert("function", fn);
            m_accumulatedToolCalls.append(acc);
        }
    }

    QJsonObject message;
    message.insert("role", "assistant");
    message.insert("content", m_accumulatedContent);
    if (!m_accumulatedToolCalls.isEmpty()) {
        message.insert("tool_calls", m_accumulatedToolCalls);
    }

    m_history.append(message);
    saveHistory();

    const QJsonArray toolCalls = message.value("tool_calls").toArray();
    if (toolCalls.isEmpty()) {
        m_busy = false;
        setUiEnabled(true);
        setStatus(QString());
        return;
    }

    if (m_rounds >= 50) {  // ADR-0024: prompt to continue instead of dying silently
        const bool cont = QMessageBox::question(
            this, tr("Long operation"),
            tr("This message has run %1 tool rounds. Keep going?").arg(m_rounds), QMessageBox::Yes | QMessageBox::No);
        if (!cont) {
            m_busy = false;
            setUiEnabled(true);
            setStatus(QString());
            appendSystemCard(tr("Stopped"), tr("You chose to stop this run."));
            return;
        }
        m_rounds = 0;
    }

    for (const auto& callValue : toolCalls) {
        const QJsonObject call = callValue.toObject();
        const QJsonObject function = call.value("function").toObject();
        const QString name = function.value("name").toString();
        const QString callId = call.value("id").toString();

        QJsonObject callArgs;
        if (function.value("arguments").toVariant().canConvert<QVariantMap>()) {
            callArgs = QJsonObject::fromVariantMap(function.value("arguments").toVariant().toMap());
        }

        // destructive tools require an inline yes/no confirm card (ADR-0005)
        if (isDestructive(name)) {
            emit confirmRequested(name, callId);
            const bool yes = QMessageBox::question(
                this, tr("Confirm %1").arg(name),
                tr("The assistant wants to run a destructive operation:\n%1\n\nProceed?").arg(QString::fromUtf8(QJsonDocument(callArgs).toJson(QJsonDocument::Compact))),
                QMessageBox::Yes | QMessageBox::No);
            if (!yes) {
                appendSystemCard(tr("%1 cancelled").arg(name), tr("You declined this operation."));
                QJsonObject toolMessage;
                toolMessage.insert("role", "tool");
                toolMessage.insert("tool_call_id", callId);
                toolMessage.insert("content", QStringLiteral("{\"ok\":false,\"error\":\"user declined confirmation\"}"));
                m_history.append(toolMessage);
                continue;
            }
        }

        setStatus(QString(tr("Running %1…")).arg(name));
        const QJsonObject result = AiTools::execute(name, callArgs, QStringLiteral("chat"));
        if (result.value("ok").toBool(false)) {
            appendSystemCard(tr("%1 ✓").arg(name), QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact)).left(600));
        } else {
            appendSystemCard(tr("%1 ✗").arg(name), result.value("error").toString(), true);
        }

        QJsonObject toolMessage;
        toolMessage.insert("role", "tool");
        toolMessage.insert("tool_call_id", callId);
        toolMessage.insert("content", QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact)));
        m_history.append(toolMessage);
    }

    saveHistory();
    ++m_rounds;
    sendRequest();
}

void AiChatPanel::refreshMcpStatus()
{
    auto* server = McpServer::instance();
    if (server->isRunning()) {
        setStatus(QString(tr("🟢 MCP live at %1")).arg(server->endpoint()));
    } else {
        setStatus(tr("⚪ MCP off"));
    }
}

void AiChatPanel::probeCapability()
{
    // placeholder for capability probe (P1 follow-up): sends a tiny tools request and warns on failure
}

}  // namespace Ai
