// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism Launcher AI fork - in-launcher AI assistant chatbox implementation.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 */

#include "ai/AiChatDialog.h"

#include "ai/AiTools.h"
#include "ai/AuditLogViewer.h"
#include "ai/McpServer.h"
#include "Application.h"
#include "InstanceList.h"
#include "settings/SettingsObject.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGroupBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkReply>
#include <QPushButton>
#include <QInputDialog>
#include <QMessageBox>
#include <QUuid>
#include <QSpinBox>
#include <QTextBrowser>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace Ai {

AiChatDialog::AiChatDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("AI Assistant"));
    resize(560, 680);

    auto* layout = new QVBoxLayout(this);

    m_log = new QTextBrowser(this);
    m_log->setOpenExternalLinks(true);
    m_log->setFrameShape(QFrame::NoFrame);
    layout->addWidget(m_log, 1);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setStyleSheet("color: #888; font-style: italic;");
    layout->addWidget(m_statusLabel);

    auto* inputRow = new QHBoxLayout();
    m_input = new QLineEdit(this);
    m_input->setPlaceholderText(tr("Ask me to install, search, remove or import mods…"));
    m_sendButton = new QPushButton(tr("Send"), this);
    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(m_sendButton);
    layout->addLayout(inputRow);

    auto* bottomRow = new QHBoxLayout();
    m_settingsButton = new QToolButton(this);
    m_settingsButton->setText(tr("⚙ AI settings"));
    m_settingsButton->setAutoRaise(true);
    bottomRow->addWidget(m_settingsButton);
    bottomRow->addStretch();
    layout->addLayout(bottomRow);

    connect(m_sendButton, &QPushButton::clicked, this, &AiChatDialog::onSendClicked);
    connect(m_input, &QLineEdit::returnPressed, this, &AiChatDialog::onSendClicked);
    connect(m_settingsButton, &QToolButton::clicked, this, &AiChatDialog::onSettingsClicked);

    appendMessage("ai", tr("Hey! I'm your launcher assistant 🤖 I can search Modrinth/CurseForge, install mods into "
                           "your instances, enable/disable or remove them, and import local files. "
                           "Try: “install sodium into my 1.21 instance”"));
    refreshMcpStatus();
}

void AiChatDialog::appendMessage(const QString& who, const QString& text)
{
    QString label;
    QString color;
    if (who == "user") {
        label = tr("You");
        color = "#2e7d32";
    } else if (who == "ai") {
        label = tr("AI");
        color = "#1565c0";
    } else {
        label = tr("System");
        color = "#9e9e9e";
    }
    const QString html =
        QString("<div style='margin:6px 2px;'><b style='color:%1;'>%2:</b> <span>%3</span></div>")
            .arg(color, label, QString(text).toHtmlEscaped().replace("\n", "<br/>"));
    m_log->insertHtml(html);
}

void AiChatDialog::setStatus(const QString& status)
{
    m_statusLabel->setText(status);
}

void AiChatDialog::setUiEnabled(bool enabled)
{
    m_input->setEnabled(enabled);
    m_sendButton->setEnabled(enabled);
    if (enabled) {
        m_input->setFocus();
    }
}

void AiChatDialog::finishBusy(const QString& notice)
{
    if (!notice.isEmpty()) {
        appendMessage("system", notice);
    }
    setStatus(QString());
    m_busy = false;
    setUiEnabled(true);
}

QString AiChatDialog::buildSystemPrompt() const
{
    QStringList names;
    auto* list = APPLICATION->instances();
    if (list) {
        for (int i = 0; i < list->count(); ++i) {
            if (list->at(i)) {
                names << list->at(i)->name();
            }
        }
    }
    return tr("You are the built-in AI assistant inside Prism Launcher (AI fork). "
              "You manage the user's Minecraft instances and mods through the provided tools. "
              "Rules: use tools for every real action - never invent results. "
              "If several instances exist and the user did not name one, ask which instance to use. "
              "Prefer Modrinth unless the user asks for CurseForge. "
              "Confirm with the user before deleting anything. "
              "Keep answers short and friendly. "
              "Installed instances: %1.")
            .arg(names.isEmpty() ? tr("(none)") : names.join(", "));
}

void AiChatDialog::onSendClicked()
{
    if (m_busy) {
        return;
    }
    const QString text = m_input->text().trimmed();
    if (text.isEmpty()) {
        return;
    }
    m_input->clear();
    appendMessage("user", text);

    QJsonObject message;
    message.insert("role", "user");
    message.insert("content", text);
    m_history.append(message);

    m_toolRounds = 0;
    m_busy = true;
    sendRequest();
}

void AiChatDialog::sendRequest()
{
    QString baseUrl = APPLICATION->settings()->get("AiApiBaseUrl").toString().trimmed();
    const QString model = APPLICATION->settings()->get("AiModel").toString().trimmed();
    const QString apiKey = APPLICATION->settings()->get("AiApiKey").toString();
    while (baseUrl.endsWith('/')) {
        baseUrl.chop(1);
    }
    if (baseUrl.isEmpty() || model.isEmpty()) {
        finishBusy(tr("Open ⚙ AI settings and set the API base URL and model name first."));
        return;
    }

    QJsonObject body;
    body.insert("model", model);
    QJsonArray messages;
    messages.append(QJsonObject{{"role", "system"}, {"content", buildSystemPrompt()}});
    for (const auto& message : m_history) {
        messages.append(message);
    }
    body.insert("messages", messages);

    QJsonArray tools;
    for (const auto& schema : AiTools::openAiToolSchemas()) {
        tools.append(schema);
    }
    body.insert("tools", tools);
    body.insert("tool_choice", "auto");

    QNetworkRequest request(QUrl(baseUrl + "/chat/completions"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    if (!apiKey.isEmpty()) {
        request.setRawHeader("Authorization", "Bearer " + apiKey.toUtf8());
    }
    request.setHeader(QNetworkRequest::UserAgentHeader, APPLICATION->getUserAgent());

    setStatus(tr("Thinking…"));
    setUiEnabled(false);

    QNetworkReply* reply = APPLICATION->network()->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    QTimer::singleShot(180000, reply, [reply]() {
        if (reply->isRunning()) {
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, &AiChatDialog::handleReply);
}

void AiChatDialog::handleReply()
{
    auto* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) {
        return;
    }

    const bool timedOut = reply->error() == QNetworkReply::OperationCanceledError;
    const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray data = reply->readAll();
    const QString errorString = reply->errorString();
    reply->deleteLater();

    if (!timedOut && reply->error() != QNetworkReply::NoError) {
        finishBusy(tr("AI request failed (%1): %2").arg(httpStatus > 0 ? QString::number(httpStatus) : errorString, errorString));
        return;
    }
    if (timedOut && m_history.isEmpty()) {
        finishBusy(tr("The AI request timed out."));
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        finishBusy(tr("Could not parse the AI response."));
        return;
    }

    const QJsonArray choices = document.object().value("choices").toArray();
    if (choices.isEmpty()) {
        QString apiMessage = document.object().value("error").toObject().value("message").toString();
        finishBusy(apiMessage.isEmpty() ? tr("The AI returned no choices.") : tr("AI error: %1").arg(apiMessage));
        return;
    }

    const QJsonObject message = choices.first().toObject().value("message").toObject();
    const QString content = message.value("content").toString();
    const QJsonArray toolCalls = message.value("tool_calls").toArray();

    m_history.append(message);
    if (!content.isEmpty()) {
        appendMessage("ai", content);
    }

    if (toolCalls.isEmpty()) {
        finishBusy();
        return;
    }

    if (m_toolRounds >= 6) {
        finishBusy(tr("Stopped after too many tool rounds - ask again to continue."));
        return;
    }

    for (const auto& callValue : toolCalls) {
        const QJsonObject call = callValue.toObject();
        const QJsonObject function = call.value("function").toObject();
        const QString name = function.value("name").toString();
        const QString callId = call.value("id").toString();

        QJsonObject callArgs;
        const QVariant argsVariant = function.value("arguments").toVariant();
        if (argsVariant.canConvert<QVariantMap>()) {
            callArgs = QJsonObject::fromVariantMap(argsVariant.toMap());
        }

        setStatus(QString(tr("Running %1…")).arg(name));
        const QJsonObject result = AiTools::execute(name, callArgs);

        if (result.value("ok").toBool(false)) {
            appendMessage("system", QString(tr("🔧 %1 → done")).arg(name));
        } else {
            appendMessage("system", QString(tr("🔧 %1 → failed: %2")).arg(name, result.value("error").toString()));
        }

        QJsonObject toolMessage;
        toolMessage.insert("role", "tool");
        toolMessage.insert("tool_call_id", callId);
        toolMessage.insert("content", QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact)));
        m_history.append(toolMessage);
    }

    ++m_toolRounds;
    sendRequest();
}

void AiChatDialog::refreshMcpStatus()
{
    auto* server = McpServer::instance();
    if (server->isRunning()) {
        setStatus(QString(tr("🟢 MCP server live at %1 — external AI clients can connect")).arg(server->endpoint()));
    } else {
        setStatus(tr("⚪ MCP server off — enable it in ⚙ AI settings"));
    }
}

void AiChatDialog::onSettingsClicked()
{
    auto* settings = APPLICATION->settings();

    QDialog dialog(this);
    dialog.setWindowTitle(tr("AI Assistant Settings"));

    auto* layout = new QVBoxLayout(&dialog);

    // --- provider preset (ADR-0010) ---
    auto* form = new QFormLayout();
    auto* presetBox = new QComboBox(&dialog);
    presetBox->addItems({ QStringLiteral("OpenAI"), QStringLiteral("Ollama"), QStringLiteral("LM Studio"),
                          QStringLiteral("OpenRouter"), QStringLiteral("Custom") });
    const QString currentUrl = settings->get("AiApiBaseUrl").toString();
    int presetIdx = 4;
    if (currentUrl.startsWith("https://api.openai.com")) {
        presetIdx = 0;
    } else if (currentUrl.contains(":11434")) {
        presetIdx = 1;
    } else if (currentUrl.contains(":1234")) {
        presetIdx = 2;
    } else if (currentUrl.startsWith("https://openrouter.ai")) {
        presetIdx = 3;
    }
    presetBox->setCurrentIndex(presetIdx);
    auto* urlEdit = new QLineEdit(currentUrl, &dialog);
    auto applyPreset = [&](int idx) {
        switch (idx) {
            case 0: urlEdit->setText("https://api.openai.com/v1"); break;
            case 1: urlEdit->setText("http://localhost:11434/v1"); break;
            case 2: urlEdit->setText("http://localhost:1234/v1"); break;
            case 3: urlEdit->setText("https://openrouter.ai/api/v1"); break;
            default: break;
        }
    };
    connect(presetBox, &QComboBox::currentIndexChanged, &dialog, applyPreset);
    form->addRow(tr("Provider:"), presetBox);
    form->addRow(tr("API base URL:"), urlEdit);

    // --- model dropdown from /v1/models with manual fallback (ADR-0010) ---
    auto* modelRow = new QHBoxLayout();
    auto* modelEdit = new QLineEdit(settings->get("AiModel").toString(), &dialog);
    auto* refreshModels = new QPushButton(tr("Fetch models"), &dialog);
    modelRow->addWidget(modelEdit, 1);
    modelRow->addWidget(refreshModels);
    form->addRow(tr("Model:"), modelRow);

    auto* keyEdit = new QLineEdit(settings->get("AiApiKey").toString(), &dialog);
    keyEdit->setEchoMode(QLineEdit::Password);
    keyEdit->setPlaceholderText(tr("optional, for APIs that need a key"));
    form->addRow(tr("API key:"), keyEdit);

    connect(refreshModels, &QPushButton::clicked, this, [this, urlEdit, modelEdit]() {
        QString url = urlEdit->text().trimmed();
        while (url.endsWith('/')) {
            url.chop(1);
        }
        if (url.isEmpty()) {
            return;
        }
        QNetworkRequest req(QUrl(url + "/models"));
        const QString key = APPLICATION->settings()->get("AiApiKey").toString();
        if (!key.isEmpty()) {
            req.setRawHeader("Authorization", "Bearer " + key.toUtf8());
        }
        auto* reply = APPLICATION->network()->get(req);
        connect(reply, &QNetworkReply::finished, this, [modelEdit, reply]() {
            reply->deleteLater();
            const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
            QStringList models;
            for (const auto& v : doc.object().value("data").toArray()) {
                models << v.toObject().value("id").toString();
            }
            if (models.isEmpty()) {
                QMessageBox::warning(modelEdit, tr("Models"), tr("Endpoint reported no models."));
                return;
            }
            bool ok = false;
            const QString chosen = QInputDialog::getItem(modelEdit, tr("Pick a model"), tr("Model:"), models, 0, &ok);
            if (ok && !chosen.isEmpty()) {
                modelEdit->setText(chosen);
            }
        });
    });

    // --- effort slider (ADR-0025) ---
    auto* effortSlider = new QSlider(Qt::Horizontal, &dialog);
    effortSlider->setRange(0, 100);
    effortSlider->setValue(settings->get("AiEffort").toInt());
    auto* effortLabel = new QLabel(tr("thorough ←→ fast"), &dialog);
    form->addRow(tr("Effort:"), effortSlider);
    form->addRow(QString(), effortLabel);

    // --- preference toggles (ADR-0025) ---
    auto* preferModrinth = new QCheckBox(tr("Prefer Modrinth as catalog provider"), &dialog);
    preferModrinth->setChecked(settings->get("AiPreferModrinth").toBool());
    auto* confirmInstalls = new QCheckBox(tr("Always list versions and ask before installing mods"), &dialog);
    confirmInstalls->setChecked(settings->get("AiAlwaysConfirmInstalls").toBool());
    form->addRow(QString(), preferModrinth);
    form->addRow(QString(), confirmInstalls);

    layout->addLayout(form);

    // --- MCP section (ADR-0007) ---
    auto* mcpForm = new QFormLayout();
    auto* mcpCheck = new QCheckBox(tr("Enable embedded MCP server"), &dialog);
    mcpCheck->setChecked(settings->get("AiMcpEnabled").toBool());
    auto* portSpin = new QSpinBox(&dialog);
    portSpin->setRange(1024, 65535);
    const int savedPort = settings->get("AiMcpPort").toInt();
    portSpin->setValue(savedPort > 0 ? savedPort : 8765);
    auto* trustAll = new QCheckBox(tr("Trust all instances (allow AI to touch any instance)"), &dialog);
    trustAll->setChecked(settings->get("AiTrustAll").toBool());
    mcpForm->addRow(QString(), mcpCheck);
    mcpForm->addRow(tr("MCP port:"), portSpin);
    mcpForm->addRow(QString(), trustAll);

    auto* tokenButton = new QPushButton(tr("Show / generate MCP token"), &dialog);
    auto* tokenLabel = new QLabel(QString(), &dialog);
    tokenLabel->setWordWrap(true);
    tokenLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    mcpForm->addRow(QString(), tokenButton);
    mcpForm->addRow(QString(), tokenLabel);

    auto* mcpBox = new QGroupBox(tr("MCP server"), &dialog);
    mcpBox->setLayout(mcpForm);
    layout->addWidget(mcpBox);

    connect(tokenButton, &QPushButton::clicked, this, [settings, tokenLabel]() {
        // shown once per generation with copy + regenerate (ADR-0007)
        QString token = settings->get("AiMcpToken").toString();
        if (token.isEmpty()) {
            token = QUuid::createUuid().toString(QUuid::WithoutBraces).remove('-');
            settings->set("AiMcpToken", token);
        }
        tokenLabel->setText(QString("Token: %1\n(copy it into your MCP client; regenerate to replace)")
                                .arg(token));
    });

    auto* note = new QLabel(tr("MCP endpoint: POST http://127.0.0.1:<port>/mcp (localhost only)."), &dialog);
    note->setWordWrap(true);
    auto* auditBtn = new QPushButton(tr("View AI audit log"), &dialog);
    connect(auditBtn, &QPushButton::clicked, this, [this]() {
        Ai::AuditLogViewer viewer(this);
        viewer.exec();
    });
    layout->addWidget(auditBtn);

layout->addWidget(note);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    settings->set("AiApiBaseUrl", urlEdit->text().trimmed());
    settings->set("AiModel", modelEdit->text().trimmed());
    settings->set("AiApiKey", keyEdit->text());
    settings->set("AiEffort", effortSlider->value());
    settings->set("AiPreferModrinth", preferModrinth->isChecked());
    settings->set("AiAlwaysConfirmInstalls", confirmInstalls->isChecked());
    settings->set("AiMcpEnabled", mcpCheck->isChecked());
    settings->set("AiMcpPort", portSpin->value());
    settings->set("AiTrustAll", trustAll->isChecked());

    auto* server = McpServer::instance();
    if (mcpCheck->isChecked()) {
        if (!server->isRunning() && !server->start(static_cast<quint16>(portSpin->value()), settings->get("AiMcpToken").toString())) {
            appendMessage("system", tr("MCP server could not start on port %1 (already in use?)").arg(portSpin->value()));
        }
    } else if (server->isRunning()) {
        server->stop();
    }
    setStatus(McpServer::instance()->isRunning()
                  ? QString(tr("🟢 MCP live at %1")).arg(McpServer::instance()->endpoint())
                  : tr("⚪ MCP off"));
}

}  // namespace Ai
