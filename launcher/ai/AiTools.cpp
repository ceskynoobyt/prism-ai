// SPDX-License-Identifier: GPL-3.0-only
/*
 * Prism Launcher AI fork - tool layer implementation.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, version 3.
 */

#include "ai/AiTools.h"

#include "Application.h"
#include "InstanceList.h"
#include "ResourceDownloadTask.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/ModLoaderType.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourceFolderModel.h"
#include "minecraft/PackProfile.h"
#include "modplatform/ModIndex.h"
#include "modplatform/ResourceAPI.h"
#include "modplatform/ResourceType.h"
#include "modplatform/flame/FlameAPI.h"
#include "modplatform/modrinth/ModrinthAPI.h"
#include "settings/SettingsObject.h"
#include "tasks/Task.h"
#include "ai/InstallMatch.h"
#include "InstanceImportTask.h"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVector>
#include <QDateTime>
#include <QSettings>
#include <QTextStream>

namespace Ai {

namespace {

QJsonObject makeError(const QString& message)
{
    QJsonObject res;
    res.insert("ok", false);
    res.insert("error", message);
    return res;
}

QJsonObject makeOk()
{
    QJsonObject res;
    res.insert("ok", true);
    return res;
}

QString loaderToString(ModLoaderType loader)
{
    for (const auto& [val, name] : ModLoaderType::mapping()) {
        if (loader.value() == val) {
            return QString::fromLatin1(name);
        }
    }
    return {};
}

QStringList loadersToStringList(const QSet<ModLoaderType>& loaders)
{
    QStringList out;
    for (const auto& loader : loaders) {
        const QString name = loaderToString(loader);
        if (!name.isEmpty()) {
            out << name;
        }
    }
    return out;
}

QSet<ModLoaderType> loadersFromStringList(const QStringList& list)
{
    QSet<ModLoaderType> out;
    for (const auto& wanted : list) {
        for (const auto& [val, name] : ModLoaderType::mapping()) {
            if (wanted.compare(QString::fromLatin1(name), Qt::CaseInsensitive) == 0) {
                out.insert(ModLoaderType(val));
                break;
            }
        }
    }
    return out;
}

QString versionTypeToString(const ModPlatform::IndexedVersionType& type)
{
    for (const auto& [val, name] : ModPlatform::IndexedVersionType::mapping()) {
        if (type.value() == val) {
            return QString::fromLatin1(name);
        }
    }
    return {};
}

QString providerToString(ModPlatform::ResourceProvider provider)
{
    switch (provider) {
        case ModPlatform::ResourceProvider::MODRINTH:
            return "modrinth";
        case ModPlatform::ResourceProvider::FLAME:
            return "curseforge";
    }
    return "unknown";
}

/**
 * Start a task and block the calling thread (nested event loop) until it
 * finishes or times out. Returns true when the task succeeded.
 */
bool waitTask(Task* task, int timeoutMs, QString* failReason = nullptr)
{
    auto setFail = [&failReason](const QString& reason) {
        if (failReason && failReason->isEmpty()) {
            *failReason = reason;
        }
    };
    if (!task) {
        setFail("internal error: no task was created");
        return false;
    }

    bool done = false;
    bool succeeded = false;
    QEventLoop loop;
    QObject::connect(task, &Task::succeeded, &loop, [&]() {
        succeeded = true;
        done = true;
        loop.quit();
    });
    QObject::connect(task, &Task::failed, &loop, [&](const QString& reason) {
        setFail(reason);
        done = true;
        loop.quit();
    });
    QObject::connect(task, &Task::finished, &loop, [&]() {
        done = true;
        loop.quit();
    });
    QTimer::singleShot(timeoutMs, &loop, [&]() {
        if (!done) {
            loop.quit();
        }
    });

    task->start();
    loop.exec();

    if (!done) {
        setFail("the operation timed out");
        return false;
    }
    if (succeeded) {
        return true;
    }
    if (!task->failReason().isEmpty()) {
        setFail(task->failReason());
    } else if (failReason && failReason->isEmpty()) {
        setFail("the operation failed");
    }
    return false;
}

MinecraftInstance* findInstance(const QString& nameOrPath)
{
    auto* list = APPLICATION->instances();
    if (!list) {
        return nullptr;
    }
    for (int i = 0; i < list->count(); ++i) {
        auto* inst = list->at(i);
        if (!inst) {
            continue;
        }
        if (inst->name().compare(nameOrPath, Qt::CaseInsensitive) == 0) {
            return inst;
        }
        if (QDir(inst->instanceRoot()).absolutePath() == QDir(nameOrPath).absolutePath()) {
            return inst;
        }
    }
    return nullptr;
}

QString instanceNotFoundMessage(const QString& name)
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
    if (names.isEmpty()) {
        return QString("no instances exist in this launcher yet; '%1' was not found").arg(name);
    }
    return QString("instance '%1' not found. Existing instances: %2").arg(name, names.join(", "));
}

QString instanceMcVersion(MinecraftInstance* inst)
{
    if (!inst || !inst->getPackProfile()) {
        return {};
    }
    return inst->getPackProfile()->getComponentVersion("net.minecraft");
}

QSet<ModLoaderType> instanceLoaders(MinecraftInstance* inst)
{
    if (!inst || !inst->getPackProfile()) {
        return {};
    }
    return inst->getPackProfile()->getModLoaders();
}

/** Loader families + exact installed loader versions for the matching engine (ADR-0018). */
MatchContext buildMatchContext(MinecraftInstance* inst)
{
    MatchContext ctx;
    ctx.mcVersion = instanceMcVersion(inst);
    ctx.loaderFamilies = loadersToStringList(instanceLoaders(inst));
    auto* profile = inst->getPackProfile();
    if (profile) {
        for (const auto& loader : ModLoaderType::all()) {
            const auto componentId = loader.componentId();
            if (!componentId.has_value()) {
                continue;
            }
            const QString installed = profile->getComponentVersion(*componentId);
            if (!installed.isEmpty()) {
                ctx.loaderVersions.insert(detail::loaderDisplayName(loader), installed);
            }
        }
    }
    return ctx;
}

/** Per-instance AI allowlist (ADR-0007): global trust-all overrides; default is allowed. */
bool aiAllowed(MinecraftInstance* inst, QString* why)
{
    if (APPLICATION->settings()->get("AiTrustAll").toBool()) {
        return true;
    }
    const QSettings ini(QDir(inst->instanceRoot()).filePath("instance.cfg"), QSettings::IniFormat);
    if (!ini.value(QStringLiteral("General/AiAllowed"), true).toBool() && why) {
        *why = QString("instance '%1' is not allowlisted for AI operations - enable it in the instance's AI Assistant "
                       "settings")
                   .arg(inst->name());
        return false;
    }
    return true;
}

QString aiTrashDir()
{
    return APPLICATION->dataRoot() + "/.trash";
}

/** Best-effort append-only audit trail (ADR-0008). Never blocks the action it logs. */
void auditToolCall(const QString& source, const QString& tool, const QJsonObject& args, const QJsonObject& result)
{
    QDir().mkpath(APPLICATION->dataRoot() + "/logs");
    QFile file(APPLICATION->dataRoot() + "/logs/ai_audit.log");
    if (!file.open(QIODevice::Append | QIODevice::Text)) {
        return;
    }
    QTextStream out(&file);
    out << QDateTime::currentDateTime().toString(Qt::ISODate) << '\t' << source << '\t' << tool << '\t'
        << QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact)) << '\t'
        << (result.value("ok").toBool(false) ? QStringLiteral("ok")
                                             : QStringLiteral("error: ") + result.value("error").toString())
        << '\n';
}

const ResourceAPI* pickApi(const QString& providerStr, QString* errOut)
{
    const QString provider = providerStr.toLower();
    if (provider == "curseforge" || provider == "flame") {
        if (APPLICATION->getFlameAPIKey().isEmpty()) {
            if (errOut) {
                *errOut = "the CurseForge API key is not configured in this launcher";
            }
            return nullptr;
        }
        return &FlameAPI::get();
    }
    return &ModrinthAPI::get();  // default
}

QJsonObject packToJson(const ModPlatform::IndexedPack& pack)
{
    QJsonObject obj;
    obj.insert("provider", providerToString(pack.provider));
    obj.insert("name", pack.name);
    obj.insert("slug", pack.slug);
    obj.insert("description", pack.description);
    obj.insert("project_id", pack.addonId.toString());
    return obj;
}

QJsonObject versionToJson(const ModPlatform::IndexedVersion& version)
{
    QJsonObject obj;
    obj.insert("version_id", version.fileId.toString());
    obj.insert("name", version.version);
    obj.insert("version_number", version.versionNumber);
    obj.insert("release_type", versionTypeToString(version.versionType));
    QJsonArray mcVersions;
    for (const auto& mcVersion : version.mcVersion) {
        mcVersions.append(mcVersion);
    }
    obj.insert("minecraft_versions", mcVersions);
    QJsonArray loaders;
    for (const auto& loader : version.loaders) {
        const QString name = loaderToString(loader);
        if (!name.isEmpty()) {
            loaders.append(name);
        }
    }
    obj.insert("loaders", loaders);
    obj.insert("file_name", version.fileName);
    obj.insert("date", version.date);
    return obj;
}

/** Resolve a mod filename in an instance's mods folder, tolerating the .disabled suffix. */
QStringList resolveModFileNames(MinecraftInstance* inst, const QString& wanted)
{
    QDir mods(inst->modsRoot());
    QString base = wanted;
    if (base.endsWith(".disabled", Qt::CaseInsensitive)) {
        base.chop(9);
    }
    QStringList matches;
    const auto entries = mods.entryList(QDir::Files);
    for (const auto& entry : entries) {
        QString entryBase = entry;
        if (entryBase.endsWith(".disabled", Qt::CaseInsensitive)) {
            entryBase.chop(9);
        }
        if (entryBase.compare(base, Qt::CaseInsensitive) == 0 || entry.compare(wanted, Qt::CaseInsensitive) == 0) {
            matches << entry;
        }
    }
    return matches;
}

// ---------------------------------------------------------------------------
// Tool implementations
// ---------------------------------------------------------------------------

QJsonObject toolListInstances(const QJsonObject&)
{
    auto* list = APPLICATION->instances();
    QJsonArray instances;
    if (list) {
        for (int i = 0; i < list->count(); ++i) {
            auto* inst = list->at(i);
            if (!inst) {
                continue;
            }
            QJsonObject obj;
            obj.insert("name", inst->name());
            obj.insert("type", inst->instanceType());
            const QString mcVersion = instanceMcVersion(inst);
            if (!mcVersion.isEmpty()) {
                obj.insert("minecraft_version", mcVersion);
            }
            obj.insert("mod_loaders", QJsonArray::fromStringList(loadersToStringList(instanceLoaders(inst))));
            instances.append(obj);
        }
    }
    QJsonObject res = makeOk();
    res.insert("instances", instances);
    res.insert("count", instances.size());
    return res;
}

QJsonObject toolGetInstanceInfo(const QJsonObject& args)
{
    const QString name = args.value("instance").toString().trimmed();
    if (name.isEmpty()) {
        return makeError("instance is required");
    }
    MinecraftInstance* inst = findInstance(name);
    if (!inst) {
        return makeError(instanceNotFoundMessage(name));
    }
    QJsonObject res = makeOk();
    res.insert("name", inst->name());
    res.insert("type", inst->instanceType());
    res.insert("minecraft_version", instanceMcVersion(inst));
    res.insert("mod_loaders", QJsonArray::fromStringList(loadersToStringList(instanceLoaders(inst))));
    res.insert("instance_root", inst->instanceRoot());
    res.insert("mods_dir", inst->modsRoot());
    return res;
}

QJsonObject toolListMods(const QJsonObject& args)
{
    const QString name = args.value("instance").toString().trimmed();
    if (name.isEmpty()) {
        return makeError("instance is required");
    }
    MinecraftInstance* inst = findInstance(name);
    if (!inst) {
        return makeError(instanceNotFoundMessage(name));
    }
    QDir mods(inst->modsRoot());
    const auto infos = mods.entryInfoList(QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
    QJsonArray files;
    for (const auto& info : infos) {
        QJsonObject obj;
        obj.insert("name", info.fileName());
        obj.insert("enabled", !info.fileName().endsWith(".disabled", Qt::CaseInsensitive));
        obj.insert("size_bytes", static_cast<qint64>(info.size()));
        files.append(obj);
    }
    QJsonObject res = makeOk();
    res.insert("instance", inst->name());
    res.insert("mods_dir", mods.absolutePath());
    res.insert("mods", files);
    res.insert("count", files.size());
    return res;
}

QJsonObject toolSearchMods(const QJsonObject& args)
{
    const QString query = args.value("query").toString().trimmed();
    if (query.isEmpty()) {
        return makeError("query is required");
    }
    int limit = 10;
    if (args.contains("limit")) {
        limit = qBound(1, args.value("limit").toInt(10), ResourceAPI::SearchPageSize);
    }
    const QString providerStr = args.contains("provider") ? args.value("provider").toString().toLower() : QStringLiteral("modrinth");

    QJsonArray results;
    QStringList errors;

    auto runSearch = [&](const QString& which) {
        QString pickErr;
        const ResourceAPI* api = pickApi(which, &pickErr);
        if (!api) {
            errors << QString("%1: %2").arg(which, pickErr);
            return;
        }
        ResourceAPI::SearchArgs searchArgs;
        searchArgs.type = ModPlatform::ResourceType::Mod;
        searchArgs.search = query;
        if (args.contains("loaders")) {
            QStringList loaderNames;
            for (const auto& value : args.value("loaders").toArray()) {
                loaderNames << value.toString();
            }
            searchArgs.loaders = loadersFromStringList(loaderNames);
        }
        auto [job, packs] = api->searchProjectsTask(searchArgs);
        QString fail;
        if (!job || !packs || !waitTask(job.get(), 30000, &fail)) {
            errors << QString("%1 search: %2").arg(which, fail.isEmpty() ? QStringLiteral("request failed") : fail);
            return;
        }
        for (const auto& pack : *packs) {
            if (results.size() >= limit) {
                break;
            }
            results.append(packToJson(pack));
        }
    };

    if (providerStr == "both") {
        runSearch("modrinth");
        runSearch("curseforge");
    } else {
        runSearch(providerStr);
    }

    if (results.isEmpty()) {
        if (!errors.isEmpty()) {
            return makeError(errors.join("; "));
        }
        return makeError(QString("no mods found for '%1'").arg(query));
    }
    QJsonObject res = makeOk();
    res.insert("query", query);
    res.insert("results", results);
    res.insert("count", results.size());
    if (!errors.isEmpty()) {
        res.insert("warnings", errors.join("; "));
    }
    return res;
}

QJsonObject toolGetModInfo(const QJsonObject& args)
{
    const QString projectId = args.value("project_id").toString().trimmed();
    if (projectId.isEmpty()) {
        return makeError("project_id is required");
    }
    QString pickErr;
    const ResourceAPI* api = pickApi(args.contains("provider") ? args.value("provider").toString() : QStringLiteral("modrinth"), &pickErr);
    if (!api) {
        return makeError(pickErr);
    }
    auto [job, packPtr] = api->getProjectTask(projectId, false, false);
    QString fail;
    if (!job || !packPtr || !waitTask(job.get(), 30000, &fail)) {
        return makeError(fail.isEmpty() ? "could not load project info" : fail);
    }
    QJsonObject res = makeOk();
    res.insert("pack", packToJson(*packPtr));
    return res;
}

/** Load a pack and its version list (used by get_mod_versions and install_mod). */
ModPlatform::IndexedPack::Ptr resolvePack(const ResourceAPI* api, const QString& projectId, const QString& query, QString* errOut)
{
    if (!projectId.isEmpty()) {
        auto [job, packPtr] = api->getProjectTask(projectId, false, false);
        QString fail;
        if (!job || !packPtr || !waitTask(job.get(), 30000, &fail)) {
            *errOut = fail.isEmpty() ? QStringLiteral("could not load project info") : fail;
            return nullptr;
        }
        return std::make_shared<ModPlatform::IndexedPack>(*packPtr);
    }
    ResourceAPI::SearchArgs searchArgs;
    searchArgs.type = ModPlatform::ResourceType::Mod;
    searchArgs.search = query;
    auto [job, packs] = api->searchProjectsTask(searchArgs);
    QString fail;
    if (!job || !packs || !waitTask(job.get(), 30000, &fail)) {
        *errOut = fail.isEmpty() ? QStringLiteral("mod search failed") : fail;
        return nullptr;
    }
    if (packs->isEmpty()) {
        *errOut = QString("no mods found for '%1'").arg(query);
        return nullptr;
    }
    return std::make_shared<ModPlatform::IndexedPack>(packs->first());
}

QVector<ModPlatform::IndexedVersion> fetchVersions(const ResourceAPI* api, const ModPlatform::IndexedPack::Ptr& pack,
                                                   const QSet<ModLoaderType>& loaders, QString* errOut)
{
    ResourceAPI::VersionSearchArgs versionArgs;
    versionArgs.pack = pack;
    versionArgs.resourceType = ModPlatform::ResourceType::Mod;
    versionArgs.loaders = loaders;

    QVector<ModPlatform::IndexedVersion> versions;
    ResourceAPI::Callback<QVector<ModPlatform::IndexedVersion>> callbacks;
    callbacks.onSucceed = [&versions](QVector<ModPlatform::IndexedVersion>& result) { versions = result; };
    callbacks.onFail = [errOut](const QString& reason, int) {
        if (errOut && errOut->isEmpty()) {
            *errOut = reason;
        }
    };
    auto task = api->getProjectVersions(versionArgs, callbacks);
    if (!task || !waitTask(task.get(), 30000, errOut)) {
        return {};
    }
    return versions;
}

QJsonObject toolGetModVersions(const QJsonObject& args)
{
    const QString projectId = args.value("project_id").toString().trimmed();
    if (projectId.isEmpty()) {
        return makeError("project_id is required");
    }
    QString pickErr;
    const ResourceAPI* api = pickApi(args.contains("provider") ? args.value("provider").toString() : QStringLiteral("modrinth"), &pickErr);
    if (!api) {
        return makeError(pickErr);
    }
    QString resolveErr;
    auto pack = resolvePack(api, projectId, QString(), &resolveErr);
    if (!pack) {
        return makeError(resolveErr);
    }
    QSet<ModLoaderType> loaders;
    if (args.contains("loaders")) {
        QStringList loaderNames;
        for (const auto& value : args.value("loaders").toArray()) {
            loaderNames << value.toString();
        }
        loaders = loadersFromStringList(loaderNames);
    }
    QString fail;
    const auto versions = fetchVersions(api, pack, loaders, &fail);
    if (fail.isEmpty() && versions.isEmpty()) {
        fail = "no versions found for this project";
    }
    if (!fail.isEmpty()) {
        return makeError(fail);
    }
    int limit = 15;
    if (args.contains("limit")) {
        limit = qBound(1, args.value("limit").toInt(15), 50);
    }
    QJsonArray versionArray;
    for (const auto& version : versions) {
        if (versionArray.size() >= limit) {
            break;
        }
        versionArray.append(versionToJson(version));
    }
    QJsonObject res = makeOk();
    res.insert("mod", pack->name);
    res.insert("provider", providerToString(pack->provider));
    res.insert("versions", versionArray);
    return res;
}

QJsonObject pillToJson(int rank, const ScoredVersion& sv)
{
    QJsonObject pill;
    pill.insert("rank", rank);
    pill.insert("version_id", sv.version.fileId.toString());
    pill.insert("display", sv.version.getVersionDisplayString());
    switch (sv.outline) {
        case Outline::Gold:
            pill.insert("outline", "gold");
            break;
        case Outline::Red:
            pill.insert("outline", "red");
            break;
        default:
            pill.insert("outline", "none");
            break;
    }
    if (!sv.caveat.isEmpty()) {
        pill.insert("caveat", sv.caveat);
    }
    pill.insert("release_type", versionTypeToString(sv.version.versionType));
    QJsonArray mcVersions;
    for (const auto& mcVersion : sv.version.mcVersion) {
        mcVersions.append(mcVersion);
    }
    pill.insert("minecraft_versions", mcVersions);
    return pill;
}

QJsonObject toolProposeInstall(const QJsonObject& args)
{
    const QString instanceName = args.value("instance").toString().trimmed();
    if (instanceName.isEmpty()) {
        return makeError("instance is required");
    }
    MinecraftInstance* inst = findInstance(instanceName);
    if (!inst) {
        return makeError(instanceNotFoundMessage(instanceName));
    }

    QString pickErr;
    const ResourceAPI* api =
        pickApi(args.contains("provider") ? args.value("provider").toString() : QStringLiteral("modrinth"), &pickErr);
    if (!api) {
        return makeError(pickErr);
    }

    const QString projectId = args.value("project_id").toString().trimmed();
    const QString query = args.value("query").toString().trimmed();
    if (projectId.isEmpty() && query.isEmpty()) {
        return makeError("provide either project_id or a search query");
    }

    QString resolveErr;
    auto pack = resolvePack(api, projectId, query, &resolveErr);
    if (!pack) {
        return makeError(resolveErr);
    }

    // no server-side filtering: client scoring ranks candidates and assigns outlines (ADR-0018)
    QString fail;
    const auto versions = fetchVersions(api, pack, {}, &fail);
    if (!fail.isEmpty()) {
        return makeError(fail);
    }

    const auto ctx = buildMatchContext(inst);
    const auto scored = scoreVersions(versions, ctx);
    if (scored.isEmpty()) {
        return makeError(QString("no candidate versions of '%1' fit this instance").arg(pack->name));
    }

    QJsonArray pills;
    int rank = 1;
    for (const auto& sv : scored.mid(0, 6)) {  // top 6, best -> worst
        pills.append(pillToJson(rank++, sv));
    }

    QJsonObject loaderVersions;
    for (auto it = ctx.loaderVersions.constBegin(); it != ctx.loaderVersions.constEnd(); ++it) {
        loaderVersions.insert(it.key(), it.value());
    }

    QJsonObject res = makeOk();
    res.insert("mod", pack->name);
    res.insert("provider", providerToString(pack->provider));
    res.insert("instance", inst->name());
    res.insert("minecraft_version", ctx.mcVersion);
    res.insert("loader_families", QJsonArray::fromStringList(ctx.loaderFamilies));
    res.insert("installed_loader_versions", loaderVersions);
    res.insert("pills", pills);
    res.insert("recommended_version_id", scored.first().version.fileId.toString());
    res.insert("hint", QStringLiteral(
        "Show the pills to the user: gold outline = verified exact loader match, red = may not match your loader "
        "version. Install the chosen pill with install_version."));
    return res;
}

QJsonObject toolInstallVersion(const QJsonObject& args)
{
    const QString instanceName = args.value("instance").toString().trimmed();
    if (instanceName.isEmpty()) {
        return makeError("instance is required");
    }
    MinecraftInstance* inst = findInstance(instanceName);
    if (!inst) {
        return makeError(instanceNotFoundMessage(instanceName));
    }
    QString allowErr;
    if (!aiAllowed(inst, &allowErr)) {
        return makeError(allowErr);
    }

    const QString projectId = args.value("project_id").toString().trimmed();
    const QString versionId = args.value("version_id").toString().trimmed();
    if (projectId.isEmpty() || versionId.isEmpty()) {
        return makeError("project_id and version_id are required - run propose_install first");
    }

    QString pickErr;
    const ResourceAPI* api =
        pickApi(args.contains("provider") ? args.value("provider").toString() : QStringLiteral("modrinth"), &pickErr);
    if (!api) {
        return makeError(pickErr);
    }
    QString resolveErr;
    auto pack = resolvePack(api, projectId, QString(), &resolveErr);
    if (!pack) {
        return makeError(resolveErr);
    }

    QString fail;
    const auto versions = fetchVersions(api, pack, {}, &fail);
    if (!fail.isEmpty()) {
        return makeError(fail);
    }
    std::optional<ModPlatform::IndexedVersion> chosen;
    for (const auto& version : versions) {
        if (version.fileId.toString() == versionId) {
            chosen = version;
            break;
        }
    }
    if (!chosen) {
        return makeError(QString("version '%1' was not found for this mod - run propose_install again for fresh options")
                             .arg(versionId));
    }

    ModPlatform::IndexedVersion versionToInstall = *chosen;
    versionToInstall.isCurrentlySelected = true;
    const bool indexed = !APPLICATION->settings()->get("ModMetadataDisabled").toBool();
    auto downloadTask = makeShared<ResourceDownloadTask>(pack, versionToInstall, inst->loaderModList(), indexed, "ai-install");
    if (!waitTask(downloadTask.get(), 300000, &fail)) {
        return makeError(fail.isEmpty() ? QStringLiteral("mod download failed") : fail);
    }

    QJsonObject res = makeOk();
    res.insert("file", downloadTask->getFilename());
    res.insert("mod", downloadTask->getName());
    res.insert("version", versionToInstall.getVersionDisplayString());
    res.insert("provider", providerToString(pack->provider));
    res.insert("instance", inst->name());
    return res;
}

QJsonObject toolInstallModpack(const QJsonObject& args)
{
    const QString path = args.value("path").toString().trimmed();
    const QString query = args.value("query").toString().trimmed();
    const QString providerStr =
        args.contains("provider") ? args.value("provider").toString().toLower() : QStringLiteral("modrinth");

    QUrl sourceUrl;
    QMap<QString, QString> extraInfo;
    QString label;

    if (!path.isEmpty()) {
        const QFileInfo info(path);
        if (!info.exists() || !info.isFile()) {
            return makeError(QString("file not found: %1").arg(path));
        }
        sourceUrl = QUrl::fromLocalFile(info.absoluteFilePath());
        label = info.fileName();
    } else if (!query.isEmpty()) {
        if (providerStr != "modrinth") {
            // shortcut: CurseForge catalog packs need a manual zip download for now; revisit when CF import matures
            return makeError(QStringLiteral(
                "CurseForge catalog packs cannot be auto-installed yet - download the pack's zip from its "
                "CurseForge page and pass the file path instead"));
        }
        ResourceAPI::SearchArgs searchArgs;
        searchArgs.type = ModPlatform::ResourceType::Modpack;
        searchArgs.search = query;
        auto [job, packs] = ModrinthAPI::get().searchProjectsTask(searchArgs);
        QString fail;
        if (!job || !packs || !waitTask(job.get(), 30000, &fail)) {
            return makeError(fail.isEmpty() ? QStringLiteral("modpack search failed") : fail);
        }
        if (packs->isEmpty()) {
            return makeError(QString("no modpacks found for '%1'").arg(query));
        }
        const auto& pack = packs->first();
        extraInfo.insert("pack_id", pack.addonId.toString());
        sourceUrl = QUrl("https://modrinth.com/modpack/" + pack.slug);
        label = pack.name;
    } else {
        return makeError("provide either a local file path or a search query");
    }

    // reuses Prism's own import machinery: detects Modrinth/Flame pack type and creates the instance
    InstanceImportTask importTask(sourceUrl, true, nullptr, extraInfo);
    QString fail;
    if (!waitTask(&importTask, 600000, &fail)) {
        return makeError(fail.isEmpty() ? QStringLiteral("modpack import failed") : fail);
    }

    QJsonObject res = makeOk();
    res.insert("source", label);
    res.insert("note", "A new instance was created from the pack - check list_instances for its name");
    return res;
}

QJsonObject toolDeleteMod(const QJsonObject& args)
{
    const QString instanceName = args.value("instance").toString().trimmed();
    const QString file = args.value("file").toString().trimmed();
    if (instanceName.isEmpty() || file.isEmpty()) {
        return makeError("instance and file are required");
    }
    MinecraftInstance* inst = findInstance(instanceName);
    if (!inst) {
        return makeError(instanceNotFoundMessage(instanceName));
    }
    QString allowErr;
    if (!aiAllowed(inst, &allowErr)) {
        return makeError(allowErr);
    }
    const auto matches = resolveModFileNames(inst, file);
    if (matches.isEmpty()) {
        QDir mods(inst->modsRoot());
        QJsonObject res = makeError(QString("mod '%1' not found in instance '%2'").arg(file, instanceName));
        QJsonArray hint;
        for (const auto& entry : mods.entryList(QDir::Files).mid(0, 15)) {
            hint.append(entry);
        }
        res.insert("mods_in_folder", hint);
        return res;
    }
    if (matches.size() > 1) {
        QStringList list = matches;
        return makeError(QString("'%1' is ambiguous, candidates: %2").arg(file, list.join(", ")));
    }

    // staged delete (ADR-0030): move to trash instead of hard-deleting; undoable for 7 days
    QDir mods(inst->modsRoot());
    const QString path = mods.absoluteFilePath(matches.first());
    const QString trash = aiTrashDir() + "/" + QString::number(QDateTime::currentMSecsSinceEpoch());
    QDir().mkpath(trash);
    const QString trashPath = trash + "/" + matches.first();
    bool moved = QFile::rename(path, trashPath);
    if (!moved && QFile::copy(path, trashPath)) {
        moved = QFile::remove(path);
    }
    if (!moved) {
        return makeError(QString("could not delete '%1' (file may be locked or permission denied)").arg(matches.first()));
    }

    QJsonObject res = makeOk();
    res.insert("deleted", matches.first());
    res.insert("instance", inst->name());
    res.insert("trash_path", trashPath);
    res.insert("undoable_until", QDateTime::currentDateTime().addDays(7).toString(Qt::ISODate));
    return res;
}

QJsonObject toolToggleMod(const QJsonObject& args, bool enable)
{
    const QString instanceName = args.value("instance").toString().trimmed();
    const QString file = args.value("file").toString().trimmed();
    if (instanceName.isEmpty() || file.isEmpty()) {
        return makeError("instance and file are required");
    }
    MinecraftInstance* inst = findInstance(instanceName);
    if (!inst) {
        return makeError(instanceNotFoundMessage(instanceName));
    }
    QString allowErr;
    if (!aiAllowed(inst, &allowErr)) {
        return makeError(allowErr);
    }
    const auto matches = resolveModFileNames(inst, file);
    if (matches.isEmpty()) {
        return makeError(QString("mod '%1' not found in instance '%2'").arg(file, instanceName));
    }
    if (matches.size() > 1) {
        QStringList list = matches;
        return makeError(QString("'%1' is ambiguous, candidates: %2").arg(file, list.join(", ")));
    }
    const QString current = matches.first();
    QDir mods(inst->modsRoot());

    if (enable) {
        if (!current.endsWith(".disabled", Qt::CaseInsensitive)) {
            QJsonObject res = makeOk();
            res.insert("file", current);
            res.insert("already_enabled", true);
            return res;
        }
        const QString target = current.left(current.size() - 9);
        if (!mods.rename(mods.absoluteFilePath(current), mods.absoluteFilePath(target))) {
            return makeError(QString("could not enable '%1' (permission denied?)").arg(current));
        }
        QJsonObject res = makeOk();
        res.insert("file", target);
        res.insert("enabled", true);
        return res;
    }

    if (current.endsWith(".disabled", Qt::CaseInsensitive)) {
        QJsonObject res = makeOk();
        res.insert("file", current);
        res.insert("already_disabled", true);
        return res;
    }
    const QString target = current + ".disabled";
    if (!mods.rename(mods.absoluteFilePath(current), mods.absoluteFilePath(target))) {
        return makeError(QString("could not disable '%1' (permission denied?)").arg(current));
    }
    QJsonObject res = makeOk();
    res.insert("file", target);
    res.insert("disabled", true);
    return res;
}

QJsonObject toolImportMod(const QJsonObject& args)
{
    const QString instanceName = args.value("instance").toString().trimmed();
    const QString sourcePath = args.value("path").toString().trimmed();
    if (instanceName.isEmpty() || sourcePath.isEmpty()) {
        return makeError("instance and path are required");
    }
    MinecraftInstance* inst = findInstance(instanceName);
    if (!inst) {
        return makeError(instanceNotFoundMessage(instanceName));
    }
    QString allowErr;
    if (!aiAllowed(inst, &allowErr)) {
        return makeError(allowErr);
    }
    const QFileInfo source(sourcePath);
    if (!source.exists() || !source.isFile()) {
        return makeError(QString("file not found: %1").arg(sourcePath));
    }

    QDir mods(inst->modsRoot());
    QString destName = source.fileName();
    int counter = 1;
    while (QFile::exists(mods.absoluteFilePath(destName))) {
        const QFileInfo info(destName);
        destName = QString("%1(%2).%3").arg(info.baseName(), QString::number(++counter), info.suffix());
    }
    if (!QFile::copy(source.absoluteFilePath(), mods.absoluteFilePath(destName))) {
        return makeError(QString("could not copy '%1' into the mods folder (permission denied?)").arg(sourcePath));
    }
    QJsonObject res = makeOk();
    res.insert("file", destName);
    res.insert("instance", inst->name());
    res.insert("source", source.absoluteFilePath());
    return res;
}

// ---------------------------------------------------------------------------
// Schema helpers and registry
// ---------------------------------------------------------------------------

QJsonObject strProp(const QString& description)
{
    QJsonObject prop;
    prop.insert("type", "string");
    prop.insert("description", description);
    return prop;
}

QJsonObject intProp(const QString& description)
{
    QJsonObject prop;
    prop.insert("type", "integer");
    prop.insert("description", description);
    return prop;
}

QJsonObject objSchema(std::initializer_list<std::pair<QString, QJsonObject>> properties,
                      std::initializer_list<const char*> required = {})
{
    QJsonObject props;
    for (const auto& [key, value] : properties) {
        props.insert(key, value);
    }
    QJsonObject schema;
    schema.insert("type", "object");
    schema.insert("properties", props);
    if (required.size() > 0) {
        QJsonArray req;
        for (const auto* name : required) {
            req.append(QString::fromLatin1(name));
        }
        schema.insert("required", req);
    }
    return schema;
}

}  // namespace

QList<ToolDef> AiTools::allTools()
{
    QList<ToolDef> tools;
    auto add = [&tools](const QString& name, const QString& description, const QJsonObject& schema) {
        ToolDef def;
        def.name = name;
        def.description = description;
        def.inputSchema = schema;
        tools.append(def);
    };

    add("list_instances",
        "List every Minecraft instance in the launcher with its name, type, Minecraft version and mod loaders. "
        "Use this first when the user does not say which instance they mean.",
        objSchema({}));

    add("get_instance_info",
        "Detailed info about one instance: Minecraft version, installed mod loaders, folders.",
        objSchema({{"instance", strProp("Instance name (or absolute path)")}}, {"instance"}));

    add("list_mods",
        "List the mod files currently in an instance's mods folder, including whether each is enabled "
        "(disabled mods carry a .disabled suffix).",
        objSchema({{"instance", strProp("Instance name")}}, {"instance"}));

    add("search_mods",
        "Search the Modrinth and/or CurseForge mod catalog by keyword. Returns project names, ids, descriptions and "
        "providers. Use this to find mods before installing them, and to recommend options to the user.",
        objSchema(
            {{"query", strProp("Search keywords, e.g. 'sodium' or 'journey map'")},
             {"provider", strProp("One of: modrinth (default), curseforge, both")},
             {"loaders", strProp("Optional array of mod loader filters, e.g. [\"fabric\"]")},
             {"limit", intProp("Maximum results (1-25, default 10)")}},
            {"query"}));

    add("get_mod_info",
        "Fetch catalog details for one mod project by its id (from search_mods results).",
        objSchema(
            {{"project_id", strProp("Project id on the provider (e.g. a Modrinth project id)")},
             {"provider", strProp("modrinth (default) or curseforge")}},
            {"project_id"}));

    add("get_mod_versions",
        "List available versions/files of a mod project, optionally filtered by mod loaders. "
        "Shows Minecraft versions, release type and file names.",
        objSchema(
            {{"project_id", strProp("Project id")},
             {"provider", strProp("modrinth (default) or curseforge")},
             {"loaders", strProp("Optional loader filter array")},
             {"limit", intProp("Maximum versions to return (default 15)")}},
            {"project_id"}));

    add("propose_install",
        "Find installable versions of a mod for one instance and return them as ranked candidate 'pills'. "
        "Outline 'gold' = verified against the instance's exact mod loader version; 'red' = compatible but "
        "unverified (may break). Show the pills to the user and let them choose.",
        objSchema(
            {{"instance", strProp("Instance name")},
             {"project_id", strProp("Exact project id (preferred when known)")},
             {"query", strProp("Search text used if project_id is missing")},
             {"provider", strProp("modrinth (default) or curseforge")}},
            {"instance"}));

    add("install_version",
        "Install a specific mod version (version_id from propose_install) into the instance's mods folder.",
        objSchema(
            {{"instance", strProp("Instance name")},
             {"project_id", strProp("Project id of the mod")},
             {"version_id", strProp("Version file id returned by propose_install")},
             {"provider", strProp("modrinth (default) or curseforge")}},
            {"instance", "project_id", "version_id"}));

    add("install_modpack",
        "Create a new instance from a modpack: either a local pack file path (.zip/.mr Prism understands) or a "
        "Modrinth catalog search query. CurseForge packs need the zip downloaded manually first.",
        objSchema(
            {{"path", strProp("Absolute path to a local modpack file")},
             {"query", strProp("Modrinth modpack search text (used when no path is given)")}},
            {}));

    add("delete_mod",
        "Delete a mod file from an instance's mods folder. Confirm with the user before doing this.",
        objSchema(
            {{"instance", strProp("Instance name")},
             {"file", strProp("Mod file name as shown by list_mods (without path)")}},
            {"instance", "file"}));

    add("enable_mod",
        "Re-enable a disabled mod in an instance (removes the .disabled suffix).",
        objSchema(
            {{"instance", strProp("Instance name")},
             {"file", strProp("Mod file name")}},
            {"instance", "file"}));

    add("disable_mod",
        "Disable a mod in an instance by renaming it with a .disabled suffix (the file stays on disk).",
        objSchema(
            {{"instance", strProp("Instance name")},
             {"file", strProp("Mod file name")}},
            {"instance", "file"}));

    add("import_mod",
        "Copy a mod file from a local path on disk into an instance's mods folder (e.g. a downloaded .jar).",
        objSchema(
            {{"instance", strProp("Instance name")},
             {"path", strProp("Absolute path to the local mod file")}},
            {"instance", "path"}));

    return tools;
}

QList<QJsonObject> AiTools::openAiToolSchemas()
{
    QList<QJsonObject> schemas;
    for (const auto& tool : allTools()) {
        QJsonObject function;
        function.insert("name", tool.name);
        function.insert("description", tool.description);
        function.insert("parameters", tool.inputSchema);
        QJsonObject schema;
        schema.insert("type", "function");
        schema.insert("function", function);
        schemas.append(schema);
    }
    return schemas;
}

static QJsonObject runTool(const QString& name, const QJsonObject& args)
{
    static bool busy = false;
    if (busy) {
        return makeError("another AI operation is already running; try again in a moment");
    }
    busy = true;
    auto guard = qScopeGuard([]() { busy = false; });

    if (name == "list_instances") {
        return toolListInstances(args);
    }
    if (name == "get_instance_info") {
        return toolGetInstanceInfo(args);
    }
    if (name == "list_mods") {
        return toolListMods(args);
    }
    if (name == "search_mods") {
        return toolSearchMods(args);
    }
    if (name == "get_mod_info") {
        return toolGetModInfo(args);
    }
    if (name == "get_mod_versions") {
        return toolGetModVersions(args);
    }
    if (name == "propose_install") {
        return toolProposeInstall(args);
    }
    if (name == "install_version") {
        return toolInstallVersion(args);
    }
    if (name == "install_modpack") {
        return toolInstallModpack(args);
    }
    if (name == "delete_mod") {
        return toolDeleteMod(args);
    }
    if (name == "enable_mod") {
        return toolToggleMod(args, true);
    }
    if (name == "disable_mod") {
        return toolToggleMod(args, false);
    }
    if (name == "import_mod") {
        return toolImportMod(args);
    }

    QStringList names;
    for (const auto& tool : AiTools::allTools()) {
        names << tool.name;
    }
    return makeError(QString("unknown tool '%1'. Available tools: %2").arg(name, names.join(", ")));
}

QJsonObject AiTools::execute(const QString& name, const QJsonObject& args, const QString& source)
{
    static bool purged = false;
    if (!purged) {
        purged = true;
        purgeTrash();  // staged-delete hygiene (ADR-0030), once per launch
    }
    auto result = runTool(name, args);
    auditToolCall(source, name, args, result);
    return result;
}

void AiTools::purgeTrash()
{
    QDir trash(aiTrashDir());
    if (!trash.exists()) {
        return;
    }
    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-7);
    for (const auto& entry : trash.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QFileInfo info(trash.filePath(entry));
        if (info.lastModified() < cutoff) {
            info.dir().removeRecursively();
        }
    }
}

}  // namespace Ai
