#pragma once

#include "core/enhancements/RecordStore.h"
#include "core/enhancements/Xml.h"
#include "core/loadout/Catalog.h"
#include "core/missions/Places.h"

#include <QHash>
#include <QString>
#include <QStringList>

#include <functional>
#include <initializer_list>
#include <utility>
#include <vector>

// Record-reading helpers shared by the ship catalog and the FPS catalog.
namespace core::loadout::parse {

using enh::Node;

double num(Node n, const char *attr, double fallback = 0);
double numAny(Node n, std::initializer_list<const char *> attrs, double fallback = 0);
QString textAny(Node n, std::initializer_list<const char *> attrs);
QStringList splitTags(const QString &s);

Damage damageOf(Node info);
// The first DamageInfo under `parent`, or zero damage.
Damage damageIn(Node parent);

struct Description
{
    QHash<QString, QString> header;
    QString prose;
};
Description splitDescription(const QString &raw);

QString fallbackName(const QString &id);

// Reads SEntityComponentDefaultLoadoutParams-style entries. `resolve` maps an
// entityClassReference GUID to an item id; without it the GUID is kept as
// "#<guid>" for the caller to resolve once every item is known.
std::vector<LoadoutEntry> parseLoadout(Node loadoutParent,
                                       const std::function<QString(const QString &)> &resolve = {});

Port portFromItemDef(Node def, const missions::LocText &loc);

// Maps record GUIDs to the files that hold them, by reading each file's head.
class RefIndex
{
public:
    void add(const enh::RecordStore &store, const QStringList &files);
    QString file(const QString &guid) const { return files_.value(guid); }

private:
    QHash<QString, QString> files_;
};

// Manufacturer name and code by GUID, cached.
class Manufacturers
{
public:
    Manufacturers(const enh::RecordStore &store, const missions::LocText &loc);
    std::pair<QString, QString> operator()(const QString &guid);

private:
    const enh::RecordStore &store_;
    const missions::LocText &loc_;
    RefIndex files_;
    QHash<QString, std::pair<QString, QString>> cache_;
};

// The parts of an item a port checks.
struct Fitting
{
    QString type, subType;
    int size = 0;
    QStringList tags, requiredTags;
};

bool hasTag(const QStringList &tags, const QString &tag);
bool accepts(const Port &port, const Fitting &item, const QStringList &hostTags);

}
