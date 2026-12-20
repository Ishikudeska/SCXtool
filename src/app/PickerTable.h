#pragma once

#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

// A stat as the loadout pages show it: `key` names the stat (its label's
// translation key), `value` is the text shown, and `sort` is the number that
// text stands for, or invalid when the stat has none and sorts as text.
QVariantMap statCell(const char *labelKey, const QString &label, const QString &value,
                     const QVariant &sort = {});

// Turns item-picker entries, each carrying a "stats" list of statCell()s, into
// a table: "columns" lists every stat the entries use ({key, label}, in the
// order first seen), and each entry in "items" gets its stats as "cells", a map
// from column key to {value, sort}.
QVariantMap pickerTable(const QVariantList &entries);
