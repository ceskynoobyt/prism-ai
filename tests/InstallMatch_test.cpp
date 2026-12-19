// SPDX-License-Identifier: GPL-3.0-only
/* Prism AI fork - tests for the install-candidate matching engine (ADR-0018). */

#include "ai/InstallMatch.h"

#include <QtTest>

using namespace Ai;
using namespace Ai::detail;

static ModPlatform::IndexedVersion makeVersion(const QString& versionNumber, const QStringList& mcVersions,
                                               const QSet<ModLoaderType>& loaders,
                                               const QStringList& depConstraints = {})
{
    ModPlatform::IndexedVersion v;
    v.version = versionNumber;
    v.versionNumber = versionNumber;
    v.mcVersion = mcVersions;
    v.loaders = loaders;
    v.versionType = ModPlatform::IndexedVersionType(ModPlatform::IndexedVersionTypeValue::Release);
    for (const auto& dep : depConstraints) {
        ModPlatform::Dependency d;
        d.version = dep;
        v.dependencies.append(d);
    }
    return v;
}

static MatchContext forgeCtx(const QString& installedForge = "47.3.32")
{
    MatchContext ctx;
    ctx.mcVersion = "1.20.1";
    ctx.loaderFamilies = { "forge" };
    if (!installedForge.isEmpty()) {
        ctx.loaderVersions = { { "forge", installedForge } };
    }
    return ctx;
}

class InstallMatchTest : public QObject
{
    Q_OBJECT
  private slots:
    void versionRunsExtractNumericChunks();
    void prefixMatchHonorsWildcards();
    void rangeConstraintsEvaluateNumerically();
    void dependencyConstraintGrantsGold();
    void versionNumberPatternGrantsGold();
    void compatibleUnprovenGetsRedCaveat();
    void wrongFamilyFilteredOut();
    void noGoldCapsAtThreeReds();
};

void InstallMatchTest::versionRunsExtractNumericChunks()
{
    QCOMPARE(versionRuns("1.20.1-47.3.32"), (QStringList{ "1.20.1", "47.3.32" }));
    QCOMPARE(versionRuns("no digits here"), QStringList());
}

void InstallMatchTest::prefixMatchHonorsWildcards()
{
    const QStringList installed{ "47", "3", "32" };
    QVERIFY(componentPrefixMatch("47.3.x", installed));
    QVERIFY(componentPrefixMatch("47.*", installed));
    QVERIFY(!componentPrefixMatch("48.x", installed));
    QVERIFY(!componentPrefixMatch("47.4", installed));
}

void InstallMatchTest::rangeConstraintsEvaluateNumerically()
{
    QVERIFY(constraintSatisfied(">=47.2.0", "47.3.32"));
    QVERIFY(constraintSatisfied("<48.0.0", "47.3.32"));
    QVERIFY(!constraintSatisfied(">=48.0.0", "47.3.32"));
    QVERIFY(constraintSatisfied("47.3.x", "47.3.32"));
    QVERIFY(dependencyMatches(">=47.2.0 <48.0.0", "47.3.32"));
    QVERIFY(!dependencyMatches(">=47.2.0 <48.0.0", "48.1.0"));
}

void InstallMatchTest::dependencyConstraintGrantsGold()
{
    const auto ctx = forgeCtx();
    auto v = makeVersion("1.20.1-1.0.0", { "1.20.1" }, { ModLoaderType(ModLoaderTypeValue::Forge) },
                         { ">=47.2.0 <48" });
    QVERIFY(hasExactLoaderMatch(v, ctx));
}

void InstallMatchTest::versionNumberPatternGrantsGold()
{
    const auto ctx = forgeCtx();
    auto v = makeVersion("1.20.1-47.3.32", { "1.20.1" }, { ModLoaderType(ModLoaderTypeValue::Forge) });
    QVERIFY(hasExactLoaderMatch(v, ctx));

    auto other = makeVersion("2.0.0", { "1.20.1" }, { ModLoaderType(ModLoaderTypeValue::Forge) });
    QVERIFY(!hasExactLoaderMatch(other, ctx));
}

void InstallMatchTest::compatibleUnprovenGetsRedCaveat()
{
    const auto ctx = forgeCtx();
    QVector<ModPlatform::IndexedVersion> versions;
    versions.append(makeVersion("2.0.0", { "1.20.1" }, { ModLoaderType(ModLoaderTypeValue::Forge) }));
    const auto scored = scoreVersions(versions, ctx);
    QCOMPARE(scored.size(), 1);
    QCOMPARE(static_cast<int>(scored.first().outline), static_cast<int>(Outline::Red));
    QVERIFY(!scored.first().caveat.isEmpty());
}

void InstallMatchTest::wrongFamilyFilteredOut()
{
    const auto ctx = forgeCtx();
    QVector<ModPlatform::IndexedVersion> versions;
    versions.append(makeVersion("1.0.0", { "1.20.1" }, { ModLoaderType(ModLoaderTypeValue::Fabric) }));
    QVERIFY(scoreVersions(versions, ctx).isEmpty());
}

void InstallMatchTest::noGoldCapsAtThreeReds()
{
    MatchContext ctx;
    ctx.mcVersion = "1.20.1";
    ctx.loaderFamilies = { "forge" };  // no installed version info -> nothing can be proven exact
    QVector<ModPlatform::IndexedVersion> versions;
    for (int i = 1; i <= 5; ++i) {
        versions.append(makeVersion(QString("1.%0.0").arg(i), { "1.20.1" }, { ModLoaderType(ModLoaderTypeValue::Forge) }));
    }
    const auto scored = scoreVersions(versions, ctx);
    QCOMPARE(scored.size(), 3);
    for (const auto& sv : scored) {
        QCOMPARE(static_cast<int>(sv.outline), static_cast<int>(Outline::Red));
    }
}

QTEST_GUILESS_MAIN(InstallMatchTest)
#include "InstallMatch_test.moc"
