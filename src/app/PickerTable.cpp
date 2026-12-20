#include "PickerTable.h"

#include <QSet>
#include <QStringList>

QVariantMap statCell(const char *labelKey, const QString &label, const QString &value, const QVariant &sort)
{
    return {{QStringLiteral("key"), QString::fromLatin1(labelKey)},
            {QStringLiteral("label"), label},
            {QStringLiteral("value"), value},
            {QStringLiteral("sort"), sort}};
}

QVariantMap pickerTable(const QVariantList &entries)
{
    QVariantList columns, items;
    QSet<QString> seen;
    for (const QVariant &e : entries) {
        QVariantMap item = e.toMap();
        QVariantMap cells;
        for (const QVariant &s : item.take(QStringLiteral("stats")).toList()) {
            const QVariantMap stat = s.toMap();
            const QString key = stat.value(QStringLiteral("key")).toString();
            if (key.isEmpty())
                continue;
            cells.insert(key, QVariantMap{{QStringLiteral("value"), stat.value(QStringLiteral("value"))},
                                          {QStringLiteral("sort"), stat.value(QStringLiteral("sort"))}});
            if (!seen.contains(key)) {
                seen.insert(key);
                columns << QVariantMap{{QStringLiteral("key"), key},
                                       {QStringLiteral("label"), stat.value(QStringLiteral("label"))}};
            }
        }
        item.insert(QStringLiteral("cells"), cells);
        items << item;
    }
    return {{QStringLiteral("columns"), columns}, {QStringLiteral("items"), items}};
}
