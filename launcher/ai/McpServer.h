// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism Launcher AI fork - embedded MCP (Model Context Protocol) server.
 *
 * Exposes the AiTools layer to external AI clients over Streamable HTTP at
 * http://127.0.0.1:<port>/mcp, bound to localhost only.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 */

#pragma once

#include <QMap>
#include <QObject>
#include <QTcpServer>
#include <QTcpSocket>

class QByteArray;

namespace Ai {

class McpServer : public QObject {
    Q_OBJECT
   public:
    /// Process-wide singleton.
    static McpServer* instance();

    bool start(quint16 port, const QString& token = QString());
    void stop();
    bool isRunning() const;
    quint16 port() const { return m_port; }
    QString endpoint() const;

   private slots:
    void onReadyRead();
    void onDisconnected();

   private:
    explicit McpServer(QObject* parent = nullptr);

    void processRequest(QTcpSocket* socket, const QByteArray& head, const QByteArray& body);
    void handleRpc(QTcpSocket* socket, const QJsonObject& request);
    void respondJson(QTcpSocket* socket, int status, const QJsonObject& jsonBody);
    void sendPlain(QTcpSocket* socket, int status, const QString& text);
    void acceptNoContent(QTcpSocket* socket);

    QTcpServer m_server;
    quint16 m_port = 0;
    QString m_token;
    QMap<QTcpSocket*, QByteArray> m_buffers;
};

}  // namespace Ai
