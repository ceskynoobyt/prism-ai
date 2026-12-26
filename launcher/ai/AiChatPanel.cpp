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
#include <QListWidget>
#include <QStyledItemDelegate>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSettings>
#include <QSlider>
#include <QTextStream>
#include <QToolButton>
#include <QVBoxLayout>

namespace Ai {

// ---- Prism AI fork: real chat bubbles (ADR-0032) ----
// Rich-text CSS in Qt ignores border-radius/margins, so bubbles are painted by
// a custom delegate over a QListWidget — same trick as the instance cards.
namespace chatbubble {
constexpr int kRoleUser = 0;
constexpr int kRoleAi = 1;
constexpr int kRoleSystem = 2;
constexpr int kRoleCard = 3;
constexpr int kPad = 10;    // bubble inner padding
constexpr int kRadius = 12; // bubble corner radius
constexpr int kSideInset = 56; // keeps bubbles chat-width, not full-bleed
constexpr int kGap = 3;     // vertical breathing room between rows
constexpr int kEstWidth = 380; // width assumed by sizeHint (view clamps anyway)

// Word-wrap helper shared by paint and sizeHint so heights always agree.
QStringList wrapLines(const QFontMetrics& fm, const QString& text, int maxW)
{
    QStringList out;
    for (const QString& para : text.split(QLatin1Char('\n'))) {
        if (para.trimmed().isEmpty()) {
            out << QString();
            continue;
        }
        QString line;
        for (const QString& word : para.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
            const QString candidate = line.isEmpty() ? word : line + QLatin1Char(' ') + word;
            if (line.isEmpty() || fm.horizontalAdvance(candidate) <= maxW) {
                line = candidate;
            } else {
                out << line;
                line = word;
            }
        }
        if (!line.isEmpty()) {
            out << line;
        }
    }
    return out;
}

QFont bubbleFont(const QWidget* w)
{
    QFont f = w ? w->font() : QApplication::font();
    return f;
}

// Bubble geometry for one row: side insets + wrapped text height.
QRect bubbleRect(int rowW, int role, const QFont& f, const QString& text, int& lineCount)
{
    QFontMetrics fm(f);
    const int inset = (role == kRoleUser) ? kSideInset : kGap;
    const int avail = qMax(60, rowW - inset - kSideInset);
    const QStringList lines = wrapLines(fm, text, avail - 2 * kPad);
    lineCount = qMax(1, lines.size());
    const int h = lines.size() * fm.lineSpacing() + 2 * kPad;
    return QRect(inset, kGap, rowW - inset - kSideInset, h);
}
}  // namespace chatbubble

class ChatBubbleDelegate : public QStyledItemDelegate
{
   public:
    explicit ChatBubbleDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        using namespace chatbubble;
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QString role = index.data(Qt::UserRole).toString();
        const QString text = opt.text;
        const int roleIdx = (role == "user") ? kRoleUser
                            : (role == "ai") ? kRoleAi
                            : (role == "card") ? kRoleCard
                                              : kRoleSystem;

        painter->save();
        painter->setClipRect(opt.rect);
        painter->setRenderHint(QPainter::Antialiasing, true);

        const QFont f = bubbleFont(opt.widget);
        QFontMetrics fm(f);

        if (roleIdx == kRoleSystem) {
            // quiet centered caption, no bubble
            painter->setFont(f);
            painter->setPen(QColor("#7a808b"));
            painter->drawText(opt.rect, Qt::AlignCenter | Qt::TextWordWrap, text);
            painter->restore();
            return;
        }

        int lines = 1;
        QRect b = bubbleRect(opt.rect.width(), roleIdx, f, text, lines);
        b.moveTo(opt.rect.topLeft() + QPoint(b.x(), b.y()));

        const bool isCard = roleIdx == kRoleCard;
        const bool err = index.data(Qt::UserRole + 3).toBool();

        QColor bg = (roleIdx == kRoleUser) ? QColor("#3d5220")
                                           : QColor("#22262e");
        QColor fg = (roleIdx == kRoleUser) ? QColor("#e2f5c0") : QColor("#eceef2");
        if (isCard) {
            bg = QColor("#1b1d23");
        }

        painter->setBrush(bg);
        painter->setPen(Qt::NoPen);
        painter->drawRoundedRect(b, kRadius, kRadius);

        if (isCard) {
            // accent strip carries state (ADR-0005)
            painter->setBrush(err ? QColor("#ff6b6b") : QColor("#9ed04c"));
            painter->drawRect(b.adjusted(0, kPad, 2, -kPad));
        }

        // wrapped lines
        painter->setFont(f);
        const QStringList wrapped = wrapLines(fm, text, b.width() - 2 * kPad);
        QRect content(b.left() + kPad + (isCard ? 3 : 0), b.top() + kPad, b.width() - 2 * kPad - 3, b.height() - 2 * kPad);
        int y = content.top();
        for (int i = 0; i < wrapped.size(); ++i) {
            const QString& ln = wrapped[i];
            if (isCard && i == 0) {
                // card title: bold, full label
                QFont bf = f;
                bf.setBold(true);
                painter->setFont(bf);
                painter->setPen(QColor("#eceef2"));
            } else if (isCard) {
                painter->setFont(f);
                painter->setPen(QColor("#9aa0a9"));
            } else {
                painter->setPen(fg);
            }
            painter->drawText(QRect(content.left(), y, content.width(), fm.lineSpacing()),
                              Qt::AlignLeft | Qt::AlignVCenter, ln);
            y += fm.lineSpacing();
        }

        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        using namespace chatbubble;
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QString role = index.data(Qt::UserRole).toString();
        const int roleIdx = (role == "user") ? kRoleUser
                            : (role == "ai") ? kRoleAi
                            : (role == "card") ? kRoleCard
                                              : kRoleSystem;
        // measure against the real viewport so bubbles never exceed it
        int w = kEstWidth;
        if (auto* lw = qobject_cast<QListWidget*>(const_cast<QWidget*>(opt.widget))) {
            w = qMax(220, lw->viewport()->width());
        }
        const QFont f = bubbleFont(opt.widget);
        if (roleIdx == kRoleSystem) {
            QFontMetrics fm(f);
            return QSize(w, fm.lineSpacing() + 2 * kGap + 4);
        }
        int lines = 1;
        QRect b = bubbleRect(w, roleIdx, f, opt.text, lines);
        return QSize(w, b.height() + 2 * kGap + 2);
    }
};

AiChatPanel::AiChatPanel(QWidget* parent) : QDockWidget(parent)
{
    setWindowTitle(tr("AI Assistant"));
    setObjectName(QStringLiteral("aiChatPanel"));
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    // scoped chrome for the redesigned assistant panel (see PrismAITheme::appStyleSheet)
    setStyleSheet(QStringLiteral(
        "QDockWidget#aiChatPanel { background:#0f1014; border:none; }"
        "QDockWidget#aiChatPanel::title { background:#14161c; color:#eceef2; font-weight:700;"
        " padding:10px 14px; font-size:14px; }"
        "QDockWidget#aiChatPanel QListWidget { background:#0f1014; border:none; }"
        "QDockWidget#aiChatPanel QListWidget::item { border:none; margin:0; }"
        "QDockWidget#aiChatPanel QLabel { background:#14161c; color:#9aa0a9; font-size:11px;"
        " border:none; padding:6px 12px; border-radius:10px; margin:2px 8px; }"
        "QDockWidget#aiChatPanel QLineEdit { background:#1b1d23; border:1px solid #2a2e36;"
        " border-radius:18px; padding:9px 14px; min-height:22px; font-size:13px; }"
        "QDockWidget#aiChatPanel QLineEdit:focus { border:1px solid #9ed04c; }"
        "QDockWidget#aiChatPanel QPushButton { background:#9ed04c; color:#131708; border:none;"
        " border-radius:18px; padding:9px 20px; font-weight:700; font-size:13px; }"
        "QDockWidget#aiChatPanel QPushButton:hover { background:#b2de6d; }"
        "QDockWidget#aiChatPanel QToolButton { background:transparent; border:none; color:#7a808b;"
        " font-size:11px; padding:4px 8px; border-radius:8px; }"
        "QDockWidget#aiChatPanel QToolButton:hover { background:#1b1d23; color:#eceef2; }"));

    auto* container = new QWidget(this);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(8, 8, 8, 8);

    m_log = new QListWidget(container);
    m_log->setFrameStyle(QFrame::NoFrame);
    m_log->setSelectionMode(QAbstractItemView::NoSelection);
    m_log->setSpacing(2);
    m_log->setItemDelegate(new ChatBubbleDelegate(m_log));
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

    // test hook: load history at boot for visual verification (PRISM_SHOT)
    if (!qEnvironmentVariableIsEmpty("PRISM_SHOT")) {
        loadHistory();
    }
}

void AiChatPanel::appendMessage(const QString& who, const QString& text)
{
    if (text.trimmed().isEmpty()) {
        return;
    }
    // Prism AI fork: chat bubbles (ADR-0032) — role travels in item data,
    // ChatBubbleDelegate paints the rounded lime/cell bubbles.
    auto* item = new QListWidgetItem(text);
    item->setData(Qt::UserRole, who);  // "user" | "ai" | "system"
    m_log->addItem(item);
    m_log->scrollToItem(item);
}

// Prism AI fork: live assistant bubble (ADR-0032). One item owns the stream
// (flagged in item data); every token updates its text and the delegate
// repaints the bubble in place — no fragmented blocks, no HTML surgery.
void AiChatPanel::renderStreamBubble()
{
    const QString body = m_accumulatedContent;
    if (body.trimmed().isEmpty()) {
        return;
    }
    constexpr int kStreamRole = Qt::UserRole + 1;
    QListWidgetItem* item = nullptr;
    if (m_log->count() > 0) {
        item = m_log->item(m_log->count() - 1);
        const bool streamMine = item && item->data(Qt::UserRole).toString() == QLatin1String("ai")
                                && item->data(kStreamRole).toBool();
        if (!streamMine) {
            item = nullptr;
        }
    }
    if (!item) {
        item = new QListWidgetItem();
        item->setData(Qt::UserRole, QLatin1String("ai"));
        item->setData(kStreamRole, true);
        m_log->addItem(item);
    }
    item->setText(body);
    m_log->scrollToItem(item);
}

void AiChatPanel::appendSystemCard(const QString& title, const QString& body, bool isError)
{
    // rich inline card (ADR-0005): accent strip carries the state, painted by
    // ChatBubbleDelegate — lime for success, red for errors
    auto* item = new QListWidgetItem(title + QLatin1Char('\n') + body);
    item->setData(Qt::UserRole, QLatin1String("card"));
    item->setData(Qt::UserRole + 3, isError);
    m_log->addItem(item);
    m_log->scrollToItem(item);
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

    // LUMA gate: the assistant is locked until an instance is selected, so the
    // AI always knows exactly which instance it manages (two identical
    // instances would otherwise be ambiguous).
    const bool locked = m_context.trimmed().isEmpty();
    m_input->setEnabled(!locked);
    m_sendButton->setEnabled(!locked);
    m_input->setPlaceholderText(locked ? tr("Select an instance to start chatting")
                                       : tr("Ask me about mods, or type / for commands"));
    if (locked) {
        appendMessage("system", tr("👆 Pick an instance on the left first — the assistant needs to know which instance it manages."));
        return;
    }

    appendMessage("system", tr("Conversation for %1.").arg(m_context));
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
    // LUMA gate: never let a message through without instance context
    if (m_context.trimmed().isEmpty()) {
        appendMessage("system", tr("Pick an instance on the left first."));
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
                    renderStreamBubble(); // live bubble, thinking included (ADR-0032)
                }
                continue;
            }
            const QString content = delta.value("content").toString();
            if (!content.isEmpty()) {
                m_accumulatedContent += content;
                renderStreamBubble();  // token-by-token live bubble (ADR-0004/0032)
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
            m_accumulatedContent += delta.value("content").toString();
            renderStreamBubble();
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
