#include "PickerTable.h"

#include <QTest>

namespace {

QVariantMap entry(const char *id, const QVariantList &stats)
{
    return {{QStringLiteral("id"), QString::fromLatin1(id)}, {QStringLiteral("stats"), stats}};
}

QStringList keys(const QVariantList &columns)
{
    QStringList out;
    for (const QVariant &c : columns)
        out << c.toMap().value(QStringLiteral("key")).toString();
    return out;
}

}

class TestPickerTable : public QObject
{
    Q_OBJECT

private slots:
    void columnsInFirstSeenOrder()
    {
        const QVariantMap table = pickerTable(
            {entry("rifle",
                   {statCell("stat.alpha", QStringLiteral("Damage"), QStringLiteral("12"), 12.0),
                    statCell("stat.rate", QStringLiteral("Rate"), QStringLiteral("810 rpm"), 810.0)}),
             entry("beam", {statCell("stat.dps", QStringLiteral("DPS"), QStringLiteral("225"), 225.0),
                            statCell("stat.alpha", QStringLiteral("Damage"), QStringLiteral("0"), 0.0)})});
        const QVariantList columns = table.value(QStringLiteral("columns")).toList();
        QCOMPARE(keys(columns), (QStringList{QStringLiteral("stat.alpha"), QStringLiteral("stat.rate"),
                                             QStringLiteral("stat.dps")}));
        QCOMPARE(columns.first().toMap().value(QStringLiteral("label")).toString(), QStringLiteral("Damage"));
    }

    void cellsByColumn()
    {
        const QVariantMap table = pickerTable(
            {entry("scope", {statCell("stat.zoom", QStringLiteral("Zoom"), QStringLiteral("4×"), 4.0),
                             statCell("stat.track", QStringLiteral("Tracking"), QStringLiteral("IR"))}),
             entry("bare", {})});
        const QVariantList items = table.value(QStringLiteral("items")).toList();
        QCOMPARE(items.size(), 2);
        const QVariantMap scope = items[0].toMap();
        QVERIFY(!scope.contains(QStringLiteral("stats")));
        QCOMPARE(scope.value(QStringLiteral("id")).toString(), QStringLiteral("scope"));
        const QVariantMap cells = scope.value(QStringLiteral("cells")).toMap();
        const QVariantMap zoom = cells.value(QStringLiteral("stat.zoom")).toMap();
        QCOMPARE(zoom.value(QStringLiteral("value")).toString(), QStringLiteral("4×"));
        QCOMPARE(zoom.value(QStringLiteral("sort")).toDouble(), 4.0);
        // A text-only stat has no sort number, so the picker sorts it as text.
        QVERIFY(!cells.value(QStringLiteral("stat.track")).toMap().value(QStringLiteral("sort")).isValid());
        QVERIFY(items[1].toMap().value(QStringLiteral("cells")).toMap().isEmpty());
    }

    void emptyList()
    {
        const QVariantMap table = pickerTable({});
        QVERIFY(table.value(QStringLiteral("columns")).toList().isEmpty());
        QVERIFY(table.value(QStringLiteral("items")).toList().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestPickerTable)
#include "tst_pickertable.moc"
