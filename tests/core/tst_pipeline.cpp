#include "../engine/DcbBuilder.h"
#include "../engine/P4kBuilder.h"
#include "core/enhancements/RecordStore.h"
#include "core/pipeline/Extraction.h"
#include "core/pipeline/Patcher.h"
#include "core/util/OrderedParallel.h"
#include "engine/forge/DotNetFormat.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <algorithm>

using namespace core;
using testing::DataType;
using testing::DcbBuilder;
using testing::Inst;

namespace {

void writeFile(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        qFatal("cannot open %s", qPrintable(f.fileName()));
    f.write(bytes);
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        qFatal("cannot open %s", qPrintable(f.fileName()));
    return f.readAll();
}

std::vector<std::uint8_t> buildDcb()
{
    DcbBuilder b;
    const auto info = b.addStruct("Info");
    b.addProperty(info, "name", DataType::String);
    const auto holder = b.addStruct("Holder");
    b.addProperty(holder, "info", DataType::Class, testing::Conversion::Attribute,
                  static_cast<std::uint16_t>(info));
    b.addInstance(holder, Inst().u32(b.text("old")));
    b.addInstance(holder, Inst().u32(b.text("other")));
    b.addRecord("Holder.Kept", "libs/foundry/records/entities/scitem/ships/kept.xml", holder, 0,
                testing::makeGuid(1));
    b.addRecord("Holder.Mission", "libs/foundry/records/missionbroker/pu_missions/m.xml", holder, 1,
                testing::makeGuid(2));
    b.addRecord("Holder.Dropped", "libs/foundry/records/tagdatabase/dropped.xml", holder, 1,
                testing::makeGuid(3));
    return b.build();
}

QString buildP4k(const QTemporaryDir &dir)
{
    testing::P4kBuilder builder;
    builder.add(
        {"Data/Localization/english/global.ini", testing::bytesOf("\xEF\xBB\xBFkey=Value\r\n"), 100, false});
    builder.add(
        {"Data/Localization/german_(germany)/global.ini", testing::bytesOf("key=Wert\r\n"), 100, false});
    builder.add({"Data/Game2.dcb", buildDcb(), 100, false});
    const auto bytes = builder.build();
    const QString path = dir.filePath(QStringLiteral("StarCitizen/LIVE/Data.p4k"));
    writeFile(path,
              QByteArray(reinterpret_cast<const char *>(bytes.data()), static_cast<qsizetype>(bytes.size())));
    return path;
}

std::shared_ptr<const engine::p4k::Archive> open(const QString &path)
{
    auto archive = engine::p4k::Archive::open(std::filesystem::path(path.toStdU16String()));
    return archive ? *archive : nullptr;
}

const QByteArray kKeptXml =
    "<Holder.Kept __type=\"Holder\" __ref=\"08070605-0403-0201-100f-0e0d0c0b0a09\" "
    "__path=\"libs/foundry/records/entities/scitem/ships/kept.xml\" __team=\"Unknown\">\r\n"
    "  <info name=\"old\" />\r\n"
    "</Holder.Kept>";

const QByteArray kKeptXmlPacked =
    "<Holder.Kept __type=\"Holder\" __ref=\"08070605-0403-0201-100f-0e0d0c0b0a09\" "
    "__path=\"libs/foundry/records/entities/scitem/ships/kept.xml\" __team=\"Unknown\">"
    "<info name=\"old\" />"
    "</Holder.Kept>";

// Old caches are deleted on a background thread.
bool waitUntilGone(const QString &dir, const QString &pattern)
{
    for (int i = 0; i < 100; ++i) {
        if (QDir(dir).entryList({pattern}, QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty())
            return true;
        QThread::msleep(50);
    }
    return false;
}

QString patch(const QString &xpath, const QString &expected, const QString &set)
{
    return QStringLiteral(R"({"xpath": "%1", "attribute": "name", "expected": "%2", "set": "%3"})")
        .arg(xpath, expected, set);
}

}

class TestPipeline : public QObject
{
    Q_OBJECT

private slots:
    void extractsBaseIniAndStamps()
    {
        QTemporaryDir dir;
        const QString p4k = buildP4k(dir);
        auto archive = open(p4k);
        QVERIFY(archive);
        const QString base = dir.filePath(QStringLiteral("data/LIVE/cache/base.ini"));
        QVERIFY(!baseIniIsFresh(p4k, base));
        QVERIFY(extractBaseIni(*archive, base));
        QCOMPARE(readAll(base), QByteArray("\xEF\xBB\xBFkey=Value\r\n"));
        QVERIFY(baseIniIsFresh(p4k, base));

        archive.reset();
        QFile f(p4k);
        QVERIFY(f.open(QIODevice::Append));
        f.write("x");
        f.close();
        QVERIFY(!baseIniIsFresh(p4k, base));
    }

    void buildsDataForgeCacheFromKeptSubtrees()
    {
        QTemporaryDir dir;
        const QString p4k = buildP4k(dir);
        auto archive = open(p4k);
        const QString cache = dir.filePath(QStringLiteral("Local/LIVE/cache/dataforge"));
        QVERIFY(!dataForgeCacheIsFresh(p4k, cache));

        QStringList steps;
        auto result = extractDataForge(*archive, cache, dir.filePath(QStringLiteral("no-patches")),
                                       [&steps](const QString &step, qint64, qint64) {
                                           if (!steps.contains(step))
                                               steps << step;
                                       });
        QVERIFY2(result, result ? "" : result.error().message.c_str());
        QCOMPARE(result->records, std::size_t(2));
        QVERIFY(steps.contains(QStringLiteral("progress.converting_dataforge_records")));

        const QString records = dataForgeRecordsDir(cache);
        QVERIFY(QFileInfo::exists(enh::RecordStore::packPath(records)));
        QVERIFY(!QFileInfo::exists(records));
        auto store = enh::RecordStore::scan(records);
        QCOMPARE(store->fileCount(), qsizetype(2));
        QCOMPARE(store->read(store->absolute(QStringLiteral("entities/scitem/ships/kept.xml"))),
                 kKeptXmlPacked);
        QVERIFY(store->load(store->absolute(QStringLiteral("missionbroker/pu_missions/m.xml"))));
        QVERIFY(!store->dirExists(QStringLiteral("tagdatabase")));
        QVERIFY(dataForgeRecordsExist(cache));
        QVERIFY(dataForgeCacheIsFresh(p4k, cache));
        QVERIFY(!QFileInfo::exists(cache + QStringLiteral("/raw.new")));
        QVERIFY(!QFileInfo::exists(cache + QStringLiteral("/raw.old")));

        // An open store holds the pack open, and Windows will not move a folder with an open file in it.
        store.reset();
        writeFile(cache + QStringLiteral("/raw/stale.txt"), "old build");
        QVERIFY(extractDataForge(*archive, cache, dir.filePath(QStringLiteral("no-patches"))));
        QVERIFY(!QFileInfo::exists(cache + QStringLiteral("/raw/stale.txt")));
        QVERIFY(waitUntilGone(cache, QStringLiteral("raw.discard-*")));

        QVERIFY(QDir(cache + QStringLiteral("/raw")).removeRecursively());
        QVERIFY(!dataForgeRecordsExist(cache));
        QVERIFY(!dataForgeCacheIsFresh(p4k, cache));
    }

    void replacesAnOlderCacheOfFiles()
    {
        QTemporaryDir dir;
        const QString p4k = buildP4k(dir);
        auto archive = open(p4k);
        const QString cache = dir.filePath(QStringLiteral("cache"));
        const QString records = dataForgeRecordsDir(cache);
        writeFile(records + QStringLiteral("/entities/scitem/ships/kept.xml"), kKeptXml);
        writeFile(records + QStringLiteral("/entities/scitem/ships/old.xml"), kKeptXml);
        QVERIFY(dataForgeRecordsExist(cache));
        auto store = enh::RecordStore::scan(records);
        QCOMPARE(store->fileCount(), qsizetype(2));
        QVERIFY(store->load(store->absolute(QStringLiteral("entities/scitem/ships/kept.xml"))));
        QCOMPARE(store->read(store->absolute(QStringLiteral("entities/scitem/ships/old.xml"))), kKeptXml);

        QVERIFY(extractDataForge(*archive, cache, dir.filePath(QStringLiteral("no-patches"))));
        store = enh::RecordStore::scan(records);
        QCOMPARE(store->fileCount(), qsizetype(2));
        QCOMPARE(store->glob(QStringLiteral("entities/scitem/ships"), QStringLiteral("*.xml")).size(), 1);
        QVERIFY(waitUntilGone(cache, QStringLiteral("raw.discard-*")));
    }

    void patchesAreAppliedWhileExtracting()
    {
        QTemporaryDir dir;
        const QString p4k = buildP4k(dir);
        auto archive = open(p4k);
        const QString patches = dir.filePath(QStringLiteral("patches"));
        writeFile(patches + QStringLiteral("/kept.patch.json"),
                  QStringLiteral(R"({"target": "entities/scitem/ships/kept.xml", "edits": [%1]})")
                      .arg(patch(QStringLiteral(".//info"), QStringLiteral("old"), QStringLiteral("new")))
                      .toUtf8());
        writeFile(patches + QStringLiteral("/gone.patch.json"),
                  QStringLiteral(R"({"target": "entities/gone.xml", "edits": [%1]})")
                      .arg(patch(QStringLiteral(".//info"), QStringLiteral("old"), QStringLiteral("new")))
                      .toUtf8());
        const QString cache = dir.filePath(QStringLiteral("cache"));
        const auto result = extractDataForge(*archive, cache, patches);
        QVERIFY(result);
        QCOMPARE(result->patches.patchesSeen, 2);
        QCOMPARE(result->patches.filesRewritten, 1);
        QCOMPARE(result->patches.editsApplied, 1);
        QCOMPARE(result->patches.errors,
                 QStringList{QStringLiteral("patch target missing: entities/gone.xml")});
        const auto store = enh::RecordStore::scan(dataForgeRecordsDir(cache));
        QByteArray expected = kKeptXmlPacked;
        expected.replace("name=\"old\"", "name=\"new\"");
        QCOMPARE(store->read(store->absolute(QStringLiteral("entities/scitem/ships/kept.xml"))), expected);
    }

    void forEachInOrderVisitsInOrder()
    {
        std::vector<int> seen;
        forEachInOrder(
            1000, [](std::size_t i) { return int(i) * 2; },
            [&](std::size_t i, int value) {
                QCOMPARE(value, int(i) * 2);
                seen.push_back(value);
            });
        QCOMPARE(seen.size(), std::size_t(1000));
        QVERIFY(std::is_sorted(seen.begin(), seen.end()));

        std::size_t visited = 0;
        forEachInOrder(
            1000, [](std::size_t i) { return QString::number(i); },
            [&](std::size_t, const QString &) { return ++visited < 10; });
        QCOMPARE(visited, std::size_t(10));
    }

    void writesTagTable()
    {
        DcbBuilder b;
        const auto tag = b.addStruct("Tag");
        b.addProperty(tag, "tagName", DataType::String);
        b.addProperty(tag, "children", DataType::Reference, testing::Conversion::ComplexArray);
        const auto other = b.addStruct("TagDatabase");
        b.addProperty(other, "name", DataType::String);
        const auto children = b.addPool(engine::forge::Pool::Reference, {Inst().ref(testing::makeGuid(2))});
        b.addInstance(tag, Inst().u32(b.text("Stanton")).array(1, children));
        b.addInstance(tag, Inst().u32(b.text("Stanton2")).array(0, 0));
        b.addInstance(other, Inst().u32(b.text("db")));
        const std::string file = "libs/foundry/records/tagdatabase/tagdatabase.tagdatabase.xml";
        b.addRecord("TagDatabase.TagDatabase", file, other, 0, testing::makeGuid(9));
        b.addRecord("Tag.Stanton", file, tag, 0, testing::makeGuid(1));
        b.addRecord("Tag.Stanton2", file, tag, 1, testing::makeGuid(2));
        auto forge = engine::forge::DataForge::load(b.build());
        QVERIFY(forge);

        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("raw/tags.tsv"));
        const auto written = writeTagTable(*forge, path);
        QVERIFY(written);
        QCOMPARE(*written, std::size_t(2));
        const std::string stanton = engine::forge::formatGuid(testing::makeGuid(1).data());
        const std::string stanton2 = engine::forge::formatGuid(testing::makeGuid(2).data());
        QCOMPARE(readAll(path), QByteArray::fromStdString(stanton + "\tStanton\t\n" + stanton2 +
                                                          "\tStanton2\t" + stanton + "\n"));
    }

    void dataForgeCacheHasTagTable()
    {
        QTemporaryDir dir;
        const QString p4k = buildP4k(dir);
        auto archive = open(p4k);
        const QString cache = dir.filePath(QStringLiteral("cache"));
        QVERIFY(extractDataForge(*archive, cache, dir.filePath(QStringLiteral("no-patches"))));
        QCOMPARE(dataForgeTagTablePath(cache), cache + QStringLiteral("/raw/tags.tsv"));
        QVERIFY(QFileInfo::exists(dataForgeTagTablePath(cache)));
        QVERIFY(dataForgeKeepSubpaths().contains(QStringLiteral("missiondata/pu_locations")));
        QCOMPARE(dataForgeVehiclesDir(cache), cache + QStringLiteral("/raw/vehicles"));
        QVERIFY(QFileInfo(dataForgeVehiclesDir(cache)).isDir());
        QVERIFY(dataForgeKeepSubpaths().contains(QStringLiteral("scitemmanufacturer")));
    }

    void extractsGameConfig()
    {
        testing::P4kBuilder builder;
        builder.add({"Data/Libs/Config/Profiles/default/attributes.xml",
                     testing::bytesOf("<Attributes Version=\"35\" />"), 100, false});
        builder.add({"Data/Libs/Config/defaultProfile.xml", testing::bytesOf("<profile />"), 100, false});
        builder.add({"Data/Libs/Config/keybinding_localization.xml", testing::bytesOf("<LocalizedKeys />"),
                     100, false});
        const auto bytes = builder.build();
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("Data.p4k"));
        writeFile(path, QByteArray(reinterpret_cast<const char *>(bytes.data()),
                                   static_cast<qsizetype>(bytes.size())));
        const auto archive = open(path);
        QVERIFY(archive);
        const QString cache = dir.filePath(QStringLiteral("cache"));
        QVERIFY(!gameConfigIsFresh(path, cache));
        const auto written = extractGameConfig(*archive, cache);
        QVERIFY(written);
        QCOMPARE(*written, std::size_t(3));
        QCOMPARE(readAll(gameConfigDir(cache) + QStringLiteral("/attributes.xml")),
                 QByteArray("<Attributes Version=\"35\" />"));
        QCOMPARE(readAll(gameConfigDir(cache) + QStringLiteral("/defaultProfile.xml")),
                 QByteArray("<profile />"));
        QVERIFY(gameConfigIsFresh(path, cache));
        QFile::remove(gameConfigDir(cache) + QStringLiteral("/keybinding_localization.xml"));
        QVERIFY(!gameConfigIsFresh(path, cache));
    }

    void gameConfigMissingIsReportedNotFatal()
    {
        QTemporaryDir dir;
        const auto archive = open(buildP4k(dir));
        QVERIFY(archive);
        QVERIFY(!extractGameConfig(*archive, dir.filePath(QStringLiteral("cache"))));
        const auto result = extractDataForge(*archive, dir.filePath(QStringLiteral("forge")),
                                             dir.filePath(QStringLiteral("no-patches")));
        QVERIFY(result);
        QCOMPARE(result->configFiles, std::size_t(0));
        QVERIFY(!result->configError.isEmpty());
    }

    void writesVehicleDefinitions()
    {
        testing::P4kBuilder builder;
        const std::string xml = "Data/Scripts/Entities/Vehicles/Implementations/Xml/";
        builder.add({xml + "AEGS_Test.xml", testing::bytesOf("<Vehicle name=\"AEGS_Test\" />"), 100, false});
        builder.add(
            {xml + "Modifications/AEGS_Test_Variant.xml", testing::bytesOf("<Modifications />"), 100, false});
        builder.add({xml + "readme.txt", testing::bytesOf("not a vehicle"), 100, false});
        builder.add({"Data/Scripts/Entities/Other/Thing.xml", testing::bytesOf("<Thing />"), 100, false});
        const auto bytes = builder.build();
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("Data.p4k"));
        writeFile(path, QByteArray(reinterpret_cast<const char *>(bytes.data()),
                                   static_cast<qsizetype>(bytes.size())));
        const auto archive = open(path);
        QVERIFY(archive);
        const QString out = dir.filePath(QStringLiteral("vehicles"));
        const auto written = writeVehicleDefinitions(*archive, out);
        QVERIFY(written);
        QCOMPARE(*written, std::size_t(2));
        QCOMPARE(readAll(out + QStringLiteral("/aegs_test.xml")),
                 QByteArray("<Vehicle name=\"AEGS_Test\" />"));
        QCOMPARE(readAll(out + QStringLiteral("/modifications/aegs_test_variant.xml")),
                 QByteArray("<Modifications />"));
        QVERIFY(!QFileInfo::exists(out + QStringLiteral("/readme.txt")));
    }

    void exportsGameData()
    {
        QTemporaryDir dir;
        const auto archive = open(buildP4k(dir));
        QVERIFY(archive);
        const QString out = dir.filePath(QStringLiteral("export/game_data.json"));
        QStringList steps;
        const auto lines = exportGameData(*archive, out, {}, {}, QStringLiteral("LIVE"),
                                          [&](const QString &step, qint64, qint64) { steps << step; });
        QVERIFY2(lines, lines ? "" : lines.error().message.c_str());
        QVERIFY(lines->contains(QStringLiteral("Weapons: 0 (0 guns + 0 missiles)")));
        QCOMPARE(steps.size(), 3);
        const QByteArray json = readAll(out);
        QVERIFY(json.startsWith("{\r\n  \"schema_version\": 1,\r\n"));
        QVERIFY(json.contains("\"channel\": \"LIVE\""));
        QVERIFY(json.endsWith("\"racks\": []\r\n}\r\n"));
    }

    void patchesAreAppliedAndIdempotent()
    {
        QTemporaryDir dir;
        const QString records = dir.filePath(QStringLiteral("records"));
        writeFile(records + QStringLiteral("/entities/scitem/ships/kept.xml"), kKeptXml);
        const QString patches = dir.filePath(QStringLiteral("patches"));
        writeFile(
            patches + QStringLiteral("/entities/kept.patch.json"),
            QStringLiteral(R"({"target": "entities/scitem/ships/kept.xml", "description": "test",
                                     "edits": [%1, %2, %3]})")
                .arg(patch(QStringLiteral(".//info"), QStringLiteral("old"), QStringLiteral("new")),
                     patch(QStringLiteral(".//info"), QStringLiteral("something else"), QStringLiteral("x")),
                     patch(QStringLiteral(".//missing"), QStringLiteral("old"), QStringLiteral("new")))
                .toUtf8());

        PatchReport report = applyPatches(patches, records);
        QCOMPARE(report.patchesSeen, 1);
        QCOMPARE(report.filesRewritten, 1);
        QCOMPARE(report.editsApplied, 1);
        QCOMPARE(report.editsMismatched, 1);
        QCOMPARE(report.editsUnmatched, 1);
        QVERIFY(report.errors.isEmpty());
        QByteArray expected = kKeptXml;
        expected.replace("name=\"old\"", "name=\"new\"");
        QCOMPARE(readAll(records + QStringLiteral("/entities/scitem/ships/kept.xml")), expected);

        report = applyPatches(patches, records);
        QCOMPARE(report.editsApplied, 0);
        QCOMPARE(report.editsAlreadyApplied, 1);
        QCOMPARE(report.filesRewritten, 0);
    }

    void badPatchesAreReported()
    {
        QTemporaryDir dir;
        const QString patches = dir.filePath(QStringLiteral("patches"));
        writeFile(patches + QStringLiteral("/a.patch.json"), "{not json");
        writeFile(patches + QStringLiteral("/b.patch.json"), R"({"target": "missing.xml", "edits": [{}]})");
        writeFile(patches + QStringLiteral("/c.patch.json"), R"({"edits": []})");
        const PatchReport report = applyPatches(patches, dir.filePath(QStringLiteral("records")));
        QCOMPARE(report.patchesSeen, 3);
        QCOMPARE(report.errors.size(), 3);
    }

    void bundledPatchesParse()
    {
        const QString root = QStringLiteral(SC_SOURCE_DIR "/resources/patches");
        if (!QFileInfo::exists(root))
            QSKIP("resources/patches not present");
        QVERIFY(!loadLocstringWorkarounds(root).isEmpty());
        int count = 0;
        for (QDirIterator it(root, {QStringLiteral("*.patch.json")}, QDir::Files,
                             QDirIterator::Subdirectories);
             it.hasNext(); it.next())
            ++count;
        QCOMPARE(count, 3);
    }

    void locstringWorkarounds()
    {
        QTemporaryDir dir;
        writeFile(dir.filePath(QStringLiteral("x.patch.json")),
                  R"({"target": "t.xml", "edits": [], "locstring_workarounds": [
                        {"target": "desc_a", "append_from": "desc_b", "separator": "\\n--\\n"},
                        {"target": "only_target"}]})");
        writeFile(dir.filePath(QStringLiteral("corrupt.patch.json")), "{\"locstring\xA0"
                                                                      "broken\"}");
        const auto workarounds = loadLocstringWorkarounds(dir.path());
        QCOMPARE(workarounds.size(), 1);

        IniMap entries;
        entries.insert(QStringLiteral("desc_a"), QStringLiteral("A"));
        entries.insert(QStringLiteral("desc_b"), QStringLiteral("B"));
        QCOMPARE(applyLocstringWorkarounds(entries, workarounds), 1);
        QCOMPARE(entries.value(QStringLiteral("desc_a")), QStringLiteral(R"(A\n--\nB)"));
        QCOMPARE(applyLocstringWorkarounds(entries, workarounds), 0);

        IniMap other;
        other.insert(QStringLiteral("desc_a"), QStringLiteral("A"));
        QCOMPARE(applyLocstringWorkarounds(other, workarounds), 0);
    }
};

QTEST_GUILESS_MAIN(TestPipeline)
#include "tst_pipeline.moc"
