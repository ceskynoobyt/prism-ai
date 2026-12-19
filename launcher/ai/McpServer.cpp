// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism Launcher AI fork - embedded MCP server implementation.
 *
 * Minimal Streamable HTTP transport: POST /mcp carrying JSON-RPC 2.0 messages
 * (initialize, tools/list, tools/call, ping). Bound to 127.0.0.1 only, with an
 * optional bearer-token check.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 */

#include "ai/McpServer.h"

#include "ai/AiTools.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace Ai {

namespace {

constexpr const char* kCorsHeaders =
    "Access-Control-Allow-Origin: *\r\n"
    "Access-Control-Allow-Methods: POST, GET, OPTIONS, DELETE\r\n"
    "Access-Control-Allow-Headers: Content-Type, Authorization, Mcp-Session-Id, Mcp-Protocol-Version, X-MCP-Token\r\n"
    "Access-Control-Max-Age: 86400\r\n";

constexpr int kMaxRequestBytes = 4 * 1024 * 1024;

QByteArray statusPhrase(int status)
{
    switch (status) {
        case 200:
            return "OK";
        case 202:
            return "Accepted";
        case 204:
            return "No Content";
        case 400:
            return "Bad Request";
        case 401:
            return "Unauthorized";
        case 404:
            return "Not Found";
        case 405:
            return "Method Not Allowed";
        case 413:
            return "Payload Too Large";
        case 431:
            return "Request Header Fields Too Large";
        default:
            return "Status";
    }
}

QJsonObject rpcError(int code, const QString& message)
{
    QJsonObject error;
    error.insert("code", code);
    error.insert("message", message);
    QJsonObject response;
    response.insert("jsonrpc", "2.0");
    response.insert("error", error);
    return response;
}

}  // namespace

McpServer* McpServer::instance()
{
    static McpServer s_instance;
    return &s_instance;
}

McpServer::McpServer(QObject* parent)
    : QObject(parent)
{
    connect(&m_server, &QTcpServer::newConnection, this, [this]() {
        while (m_server.hasPendingConnections()) {
            auto* socket = m_server.nextPendingConnection();
            m_buffers.insert(socket, QByteArray());
            connect(socket, &QTcpSocket::readyRead, this, &McpServer::onReadyRead);
            connect(socket, &QTcpSocket::disconnected, this, &McpServer::onDisconnected);
        }
    });
}

bool McpServer::start(quint16 port, const QString& token)
{
    if (isRunning()) {
        return true;
    }
    m_token = token.trimmed();
    if (!m_server.listen(QHostAddress(QHostAddress::LocalHost), port)) {
        qWarning() << "MCP: could not listen on 127.0.0.1:" << port << "-" << m_server.errorString();
        return false;
    }
    m_port = m_server.serverPort();
    qDebug() << "MCP: server listening on http://127.0.0.1:" << m_port << "/mcp";
    return true;
}

void McpServer::stop()
{
    m_server.close();
    m_buffers.clear();
    m_port = 0;
    qDebug() << "MCP: server stopped";
}

bool McpServer::isRunning() const
{
    return m_server.isListening();
}

QString McpServer::endpoint() const
{
    return QString("http://127.0.0.1:%1/mcp").arg(m_port);
}

void McpServer::onDisconnected()
{
    auto* socket = qobject_cast<QTcpSocket*>(sender());
    if (socket) {
        m_buffers.remove(socket);
    }
}

void McpServer::onReadyRead()
{
    auto* socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket || !m_buffers.contains(socket)) {
        return;
    }
    m_buffers[socket].append(socket->readAll());

    if (m_buffers[socket].size() > kMaxRequestBytes) {
        sendPlain(socket, 413, "payload too large");
        socket->disconnectFromHost();
        return;
    }

    const int headerEnd = m_buffers[socket].indexOf("\r\n\r\n");
    if (headerEnd < 0) {
        if (m_buffers[socket].size() > 64 * 1024) {
            sendPlain(socket, 431, "headers too large");
            socket->disconnectFromHost();
        }
        return;  // wait for more data
    }

    const QByteArray head = m_buffers[socket].left(headerEnd);

    int bodyLength = 0;
    const int contentLengthIndex = head.toLower().indexOf("\r\ncontent-length:");
    if (contentLengthIndex >= 0) {
        QByteArray value = head.mid(contentLengthIndex + 17);  // strlen("\r\ncontent-length:") == 17
        const int lineEnd = value.indexOf("\r\n");
        if (lineEnd >= 0) {
            value = value.left(lineEnd);
        }
        bodyLength = value.trimmed().toInt();
    }

    const int needed = headerEnd + 4 + bodyLength;
    if (m_buffers[socket].size() < needed) {
        return;  // body still incomplete
    }

    const QByteArray body = m_buffers[socket].mid(headerEnd + 4, bodyLength);
    m_buffers.remove(socket);  // one request per connection
    processRequest(socket, head, body);
}

void McpServer::respondJson(QTcpSocket* socket, int status, const QJsonObject& jsonBody)
{
    const QByteArray body = QJsonDocument(jsonBody).toJson(QJsonDocument::Compact);
    QByteArray response;
    response += "HTTP/1.1 " + QByteArray::number(status) + " " + statusPhrase(status) + "\r\n";
    response += "Content-Type: application/json\r\n";
    response += kCorsHeaders;
    response += "Allow: POST, GET, OPTIONS, DELETE\r\n";
    response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    response += "Connection: close\r\n\r\n";
    response += body;
    socket->write(response);
    socket->flush();
    socket->disconnectFromHost();
}

void McpServer::sendPlain(QTcpSocket* socket, int status, const QString& text)
{
    const QByteArray body = text.toUtf8();
    QByteArray response;
    response += "HTTP/1.1 " + QByteArray::number(status) + " " + statusPhrase(status) + "\r\n";
    response += "Content-Type: text/plain; charset=utf-8\r\n";
    response += kCorsHeaders;
    response += "Content-Length: " + QByteArray::number(body.size()) + "\r\n";
    response += "Connection: close\r\n\r\n";
    response += body;
    socket->write(response);
    socket->flush();
    socket->disconnectFromHost();
}

void McpServer::acceptNoContent(QTcpSocket* socket)
{
    socket->write("HTTP/1.1 202 Accepted\r\n" + QByteArray(kCorsHeaders) + "Content-Length: 0\r\nConnection: close\r\n\r\n");
    socket->flush();
    socket->disconnectFromHost();
}

void McpServer::processRequest(QTcpSocket* socket, const QByteArray& head, const QByteArray& body)
{
    const QList<QByteArray> lines = head.split('\n');
    if (lines.isEmpty()) {
        sendPlain(socket, 400, "bad request");
        return;
    }
    const QList<QByteArray> requestLine = lines.first().split(' ');
    const QByteArray method = requestLine.value(0);
    const QByteArray target = requestLine.value(1);

    QMap<QByteArray, QByteArray> headers;
    for (int i = 1; i < lines.size(); ++i) {
        QByteArray line = lines[i];
        if (line.endsWith('\r')) {
            line.chop(1);
        }
        const int colon = line.indexOf(':');
        if (colon > 0) {
            headers.insert(QString::fromUtf8(line.left(colon)).toLower().toUtf8(), line.mid(colon + 1).trimmed());
        }
    }

    if (method == "OPTIONS") {
        socket->write("HTTP/1.1 204 No Content\r\n" + QByteArray(kCorsHeaders) + "Content-Length: 0\r\nConnection: close\r\n\r\n");
        socket->flush();
        socket->disconnectFromHost();
        return;
    }

    if (target != "/mcp" && target != "/" && target != "/health") {
        respondJson(socket, 404, rpcError(-32601, "not found; the MCP endpoint is POST /mcp"));
        return;
    }

    // optional token auth
    if (!m_token.isEmpty()) {
        QString provided;
        const QByteArray auth = headers.value("authorization");
        if (!auth.isEmpty()) {
            provided = QString::fromUtf8(auth);
            if (provided.startsWith("Bearer ", Qt::CaseInsensitive)) {
                provided = provided.mid(7).trimmed();
            }
        } else {
            provided = QString::fromUtf8(headers.value("x-mcp-token"));
        }
        if (provided.compare(m_token, Qt::CaseSensitive) != 0) {
            respondJson(socket, 401, rpcError(-32001, "unauthorized: missing or wrong token"));
            return;
        }
    }

    if (method == "GET") {
        if (target == "/mcp") {
            sendPlain(socket, 405, "Method not allowed. Use POST /mcp (MCP Streamable HTTP). This server has no SSE stream.");
        } else {
            sendPlain(socket, 200,
                      QString("Prism Launcher AI MCP server\nEndpoint: POST %1/mcp\nTools exposed: %2\n")
                          .arg(QString("http://127.0.0.1:%1").arg(m_port), QString::number(AiTools::allTools().size())));
        }
        return;
    }

    if (method == "DELETE") {
        // session teardown: nothing to clean up (stateless server)
        socket->write("HTTP/1.1 200 OK\r\n" + QByteArray(kCorsHeaders) + "Content-Length: 0\r\nConnection: close\r\n\r\n");
        socket->flush();
        socket->disconnectFromHost();
        return;
    }

    if (method != "POST") {
        sendPlain(socket, 405, "Method not allowed");
        return;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        respondJson(socket, 400, rpcError(-32700, "parse error: body is not a JSON object"));
        return;
    }
    handleRpc(socket, document.object());
}

void McpServer::handleRpc(QTcpSocket* socket, const QJsonObject& request)
{
    const QJsonValue idValue = request.value("id");
    const QString method = request.value("method").toString();
    const QJsonObject params = request.value("params").toObject();

    auto respondResult = [&](const QJsonObject& result) {
        QJsonObject response;
        response.insert("jsonrpc", "2.0");
        response.insert("id", idValue);
        response.insert("result", result);
        respondJson(socket, 200, response);
    };

    if (method.startsWith("notifications/")) {
        acceptNoContent(socket);
        return;
    }

    if (method == "initialize") {
        QString protocolVersion = params.value("protocolVersion").toString();
        if (protocolVersion.isEmpty()) {
            protocolVersion = QStringLiteral("2025-03-26");
        }
        QJsonObject capabilities;
        capabilities.insert("tools", QJsonObject{{"listChanged", false}});
        QJsonObject serverInfo;
        serverInfo.insert("name", "prism-launcher-mcp");
        serverInfo.insert("title", "Prism Launcher AI");
        serverInfo.insert("version", "1.0.0");
        respondResult(QJsonObject{
            {"protocolVersion", protocolVersion},
            {"capabilities", capabilities},
            {"serverInfo", serverInfo},
            {"instructions",
             QString("Control the running Prism Launcher: list and inspect Minecraft instances, manage their mods "
                     "(install from Modrinth/CurseForge, import local files, delete, enable/disable) and search the "
                     "mod catalog.")},
        });
        return;
    }

    if (method == "ping") {
        respondResult(QJsonObject());
        return;
    }

    if (method == "tools/list") {
        QJsonArray tools;
        for (const auto& tool : AiTools::allTools()) {
            QJsonObject entry;
            entry.insert("name", tool.name);
            entry.insert("description", tool.description);
            entry.insert("inputSchema", tool.inputSchema);
            tools.append(entry);
        }
        respondResult(QJsonObject{{"tools", tools}});
        return;
    }

    if (method == "tools/call") {
        const QString toolName = params.value("name").toString();
        if (toolName.isEmpty()) {
            if (!idValue.isNull()) {
                respondJson(socket, 200, rpcError(-32602, "invalid params: missing tool name"));
            }
            return;
        }
        const QJsonObject toolArgs = params.value("arguments").toObject();
        const QJsonObject result = AiTools::execute(toolName, toolArgs, QStringLiteral("mcp"));
        const bool isError = !result.value("ok").toBool(false);
        const QString text = QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact));
        respondResult(QJsonObject{{"content", QJsonArray{QJsonObject{{"type", "text"}, {"text", text}}}},{"isError", isError}});
        return;
    }

    if (!idValue.isNull()) {
        respondJson(socket, 200, rpcError(-32601, QString("method not found: %1").arg(method)));
        return;
    }
    acceptNoContent(socket);
}

}  // namespace Ai
