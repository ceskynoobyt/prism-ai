// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism Launcher AI fork - tool layer for the embedded MCP server and the
 * in-launcher AI chatbox.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>

namespace Ai {

struct ToolDef {
    QString name;
    QString description;
    QJsonObject inputSchema;  // JSON Schema object describing the tool arguments
};

/**
 * Central registry and implementation of every AI-callable tool.
 *
 * Both interfaces - the embedded MCP server (for external AI clients) and the
 * in-launcher chatbox (for the built-in assistant) - share this single layer,
 * so they always expose identical capabilities.
 */
class AiTools {
   public:
    static QList<ToolDef> allTools();

    /// OpenAI-style function-calling schemas: {"type":"function","function":{name,description,parameters}}
    static QList<QJsonObject> openAiToolSchemas();

    /**
     * Execute a tool by name. This is a blocking call that uses a nested event
     * loop for network operations; it must run on the GUI thread.
     *
     * `source` identifies the caller ("chat" or "mcp") and is recorded in the audit log.
     * Returns a JSON object: { "ok": true, ...result fields } on success,
     * { "ok": false, "error": "..." } on failure.
     */
    static QJsonObject execute(const QString& name, const QJsonObject& args, const QString& source = QStringLiteral("chat"));

    /// Remove trash entries older than 7 days (staged deletes, ADR-0030).
    static void purgeTrash();
};

}  // namespace Ai
