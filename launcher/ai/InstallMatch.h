// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism AI fork - install candidate matching (ADR-0018).
 *
 * Pure, header-only scoring so the Qt test suite can exercise it without the GUI.
 * Gold outline = verified against the instance's exact loader version;
 * red outline = compatible but no exact-match proof.
 *
 * shortcut: constraint evaluation is approximate (prefix + simple range ops,
 * no full semver); upgrade if users report false gold pills.
 */

#pragma once

#include "minecraft/ModLoaderType.h"
#include "modplatform/ModIndex.h"

#include <QMap>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QVector>

namespace Ai {

struct MatchContext {
    QString mcVersion;  // instance's Minecraft version (may be empty = unknown)
    QStringList loaderFamilies;            // e.g. {"forge"} - ModLoaderType display names, lowercase
    QMap<QString, QString> loaderVersions; // family -> exact installed loader version, e.g. "47.3.32"
};

enum class Outline {
    None,
    Gold,
    Red
};

struct ScoredVersion {
    ModPlatform::IndexedVersion version;
    int score = 0;
    Outline outline = Outline::None;
    QString caveat;
};

namespace detail {

inline QString loaderDisplayName(ModLoaderType loader)
{
    for (const auto& [val, name] : ModLoaderType::mapping()) {
        if (loader.value() == val) {
            return QString::fromLatin1(name);
        }
    }
    return {};
}

/** Maximal numeric runs ("47.3.32") and wildcards ("x", "*") found in a string. */
inline QStringList versionRuns(const QString& s)
{
    static const QRegularExpression rx(R"(\d+(?:\.\d+)*|[xX*])");
    QStringList runs;
    auto it = rx.globalMatch(s);
    while (it.hasNext()) {
        runs << it.next().captured(0);
    }
    return runs;
}

/** Component-wise equality honoring wildcards: "47.3.x" matches installed "47.3.32". */
inline bool componentPrefixMatch(const QString& constraintRun, const QStringList& installedParts)
{
    const auto c = constraintRun.split('.', Qt::SkipEmptyParts);
    if (c.isEmpty() || installedParts.isEmpty()) {
        return false;
    }
    for (int idx = 0; idx < c.size(); ++idx) {
        const auto& part = c[idx];
        if (part == "x" || part == "X" || part == "*") {
            continue;
        }
        if (idx >= installedParts.size() || installedParts[idx] != part) {
            return false;
        }
    }
    return true;
}

/** Evaluate one constraint token (">=47.2.0", "<48", "47.3.x", bare "47.3.32"). */
inline bool constraintSatisfied(const QString& token, const QString& installedVersion)
{
    const QString trimmed = token.trimmed();
    if (trimmed.isEmpty()) {
        return false;
    }
    int start = 0;
    while (start < trimmed.size() && !(trimmed[start].isDigit() || trimmed[start] == 'x' || trimmed[start] == 'X' || trimmed[start] == '*')) {
        ++start;
    }
    const QString op = trimmed.left(start);
    const QString rest = trimmed.mid(start);

    const auto runs = versionRuns(installedVersion);
    const QStringList installedParts = runs.isEmpty() ? QStringList() : runs.first().split('.', Qt::SkipEmptyParts);
    if (installedParts.isEmpty()) {
        return false;
    }
    if (op == ">" || op == ">=" || op == "<" || op == "<=") {
        const auto c = rest.split('.', Qt::SkipEmptyParts);
        int cmp = 0;
        for (int idx = 0; idx < qMax(c.size(), installedParts.size()); ++idx) {
            const QString cv = idx < c.size() && c[idx] != "x" && c[idx] != "X" && c[idx] != "*" ? c[idx] : QStringLiteral("0");
            const QString iv = idx < installedParts.size() ? installedParts[idx] : QStringLiteral("0");
            if (cv != iv) {
                const int cVal = cv.toInt();
                const int iVal = iv.toInt();
                cmp = iVal < cVal ? -1 : (iVal > cVal ? 1 : 0);
                break;
            }
        }
        if (op == ">=") {
            return cmp >= 0;
        }
        if (op == "<=") {
            return cmp <= 0;
        }
        if (op == ">") {
            return cmp > 0;
        }
        return cmp < 0;
    }
    // "=", "~", "^" or bare version: component prefix semantics
    return componentPrefixMatch(rest, installedParts);
}

/** Does a dependency string like ">=47.2.0 <48.0.0" hold for the installed version? */
inline bool dependencyMatches(const QString& depVersion, const QString& installedVersion)
{
    const auto tokens = depVersion.split(QRegularExpression(R"(\s+|,)"), Qt::SkipEmptyParts);
    if (tokens.isEmpty()) {
        return false;
    }
    for (const auto& token : tokens) {
        if (!constraintSatisfied(token, installedVersion)) {
            return false;
        }
    }
    return true;
}

}  // namespace detail

/**
 * Exact-loader-match proof: a dependency constraint satisfied by the installed
 * loader version, or a version number that carries it ("1.20.1-47.3.32").
 * shortcut: any dependency counts as the loader dep (no project-id map available).
 */
inline bool hasExactLoaderMatch(const ModPlatform::IndexedVersion& version, const MatchContext& ctx)
{
    for (const auto& family : ctx.loaderFamilies) {
        const QString installed = ctx.loaderVersions.value(family);
        if (installed.isEmpty()) {
            continue;
        }
        for (const auto& dep : version.dependencies) {
            if (detail::dependencyMatches(dep.version, installed)) {
                return true;
            }
        }
        const QStringList installedParts = [&]() {
            const auto r = detail::versionRuns(installed);
            return r.isEmpty() ? QStringList() : r.first().split('.', Qt::SkipEmptyParts);
        }();
        for (const auto& run : detail::versionRuns(version.versionNumber)) {
            if (detail::componentPrefixMatch(run, installedParts)) {
                return true;
            }
        }
    }
    return false;
}

/** Score + rank candidate versions, best first. Outlines: gold = verified, red = compatible unproven. */
inline QList<ScoredVersion> scoreVersions(const QVector<ModPlatform::IndexedVersion>& versions,
                                          const MatchContext& ctx)
{
    QList<ScoredVersion> scored;
    for (const auto& version : versions) {
        // hard filter: wrong loader family is never a candidate (unless instance loaders unknown)
        if (!ctx.loaderFamilies.isEmpty() && !version.loaders.isEmpty()) {
            bool familyOk = false;
            for (const auto& vLoader : version.loaders) {
                if (ctx.loaderFamilies.contains(detail::loaderDisplayName(vLoader), Qt::CaseInsensitive)) {
                    familyOk = true;
                    break;
                }
            }
            if (!familyOk) {
                continue;
            }
        }

        ScoredVersion sv;
        sv.version = version;
        const bool mcUnknown = ctx.mcVersion.isEmpty() || version.mcVersion.isEmpty();
        const bool mcMatch = mcUnknown || version.mcVersion.contains(ctx.mcVersion, Qt::CaseInsensitive);
        sv.score += mcMatch ? 4 : -3;
        if (version.versionType == ModPlatform::IndexedVersionType(ModPlatform::IndexedVersionTypeValue::Release)) {
            sv.score += 2;
        } else if (version.versionType == ModPlatform::IndexedVersionType(ModPlatform::IndexedVersionTypeValue::Beta)) {
            sv.score += 1;
        }
        if (hasExactLoaderMatch(version, ctx)) {
            sv.score += 6;
            sv.outline = Outline::Gold;
        } else if (mcMatch && !ctx.loaderFamilies.isEmpty()) {
            sv.outline = Outline::Red;
            sv.caveat = QStringLiteral("may not match your loader version exactly");
        }
        scored.append(sv);
    }
    std::sort(scored.begin(), scored.end(),
              [](const ScoredVersion& a, const ScoredVersion& b) { return a.score > b.score; });
    // when nothing verified exactly, cap the list at the 3 red candidates (ADR-0018)
    bool anyGold = false;
    for (const auto& sv : scored) {
        if (sv.outline == Outline::Gold) {
            anyGold = true;
            break;
        }
    }
    if (!anyGold && scored.size() > 3) {
        scored.resize(3);
    }
    return scored;
}

}  // namespace Ai
