#include "core/loadout/Parse.h"

#include "core/enhancements/Common.h"

#include <QFile>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace core::loadout::parse {

using namespace Qt::StringLiterals;

using enh::children;
using enh::find;
using enh::get;
using enh::getOr;
using enh::iter;
using enh::qs;

double num(Node n, const char *attr, double fallback)
{
    if (!n)
        return fallback;
    const auto v = enh::toFloat(get(n, attr));
    return v && std::isfinite(*v) ? *v : fallback;
}

double numAny(Node n, std::initializer_list<const char *> attrs, double fallback)
{
    for (const char *a : attrs)
        if (get(n, a))
            return num(n, a, fallback);
    return fallback;
}

QString textAny(Node n, std::initializer_list<const char *> attrs)
{
    for (const char *a : attrs)
        if (const auto v = get(n, a))
            return qs(*v);
    return QString();
}

QStringList splitTags(const QString &s)
{
    static const QRegularExpression sep(QStringLiteral("[\\s,]+"));
    return s.split(sep, Qt::SkipEmptyParts);
}

Damage damageOf(Node info)
{
    Damage d;
    if (!info)
        return d;
    d.physical = num(info, "DamagePhysical");
    d.energy = num(info, "DamageEnergy");
    d.distortion = num(info, "DamageDistortion");
    d.thermal = num(info, "DamageThermal");
    d.biochemical = num(info, "DamageBiochemical");
    d.stun = num(info, "DamageStun");
    return d;
}

Damage damageIn(Node parent)
{
    return parent ? damageOf(find(parent, "DamageInfo")) : Damage();
}

Description splitDescription(const QString &raw)
{
    Description d;
    QStringList lines = raw.split(QStringLiteral("\\n"));
    static const QRegularExpression headerLine(
        QStringLiteral("^\\s*([A-Za-z][A-Za-z /]{0,30}):\\s*(.*?)\\s*$"));
    qsizetype i = 0;
    for (; i < lines.size(); ++i) {
        const QRegularExpressionMatch m = headerLine.match(lines[i]);
        if (!m.hasMatch())
            break;
        d.header.insert(m.captured(1).trimmed(), m.captured(2));
    }
    while (i < lines.size() && lines[i].trimmed().isEmpty())
        ++i;
    d.prose = lines.mid(i).join(u'\n').trimmed();
    if (d.prose.isEmpty() && d.header.isEmpty())
        d.prose = raw.trimmed();
    return d;
}

QString fallbackName(const QString &id)
{
    QString s = id;
    static const QRegularExpression suffix(QStringLiteral("_SCItem$"),
                                           QRegularExpression::CaseInsensitiveOption);
    s.remove(suffix);
    return s.replace(u'_', u' ').simplified();
}

std::vector<LoadoutEntry> parseLoadout(Node loadoutParent,
                                       const std::function<QString(const QString &)> &resolve)
{
    std::vector<LoadoutEntry> out;
    const Node entries = find(loadoutParent, "SItemPortLoadoutManualParams/entries");
    if (!entries)
        return out;
    for (const Node entry : children(entries)) {
        if (enh::tag(entry) != "SItemPortLoadoutEntryParams")
            continue;
        LoadoutEntry e;
        e.port = qs(getOr(entry, "itemPortName"));
        e.item = qs(getOr(entry, "entityClassName"));
        const QString ref = qs(getOr(entry, "entityClassReference"));
        if (!ref.isEmpty() && ref != qs(enh::kNullUuid))
            e.refItem = resolve ? resolve(ref) : u'#' + ref;
        if (const Node sub = find(entry, "loadout"))
            e.children = parseLoadout(sub, resolve);
        out.push_back(std::move(e));
    }
    return out;
}

Port portFromItemDef(Node def, const missions::LocText &loc)
{
    Port p;
    p.name = qs(getOr(def, "Name"));
    p.label = loc(qs(getOr(def, "DisplayName")));
    p.minSize = int(num(def, "MinSize"));
    p.maxSize = int(num(def, "MaxSize"));
    const QStringList flags = splitTags(qs(getOr(def, "Flags")));
    p.editable = !flags.contains(QStringLiteral("uneditable"));
    p.hidden = flags.contains(QStringLiteral("invisible"));
    p.portTags = splitTags(qs(getOr(def, "PortTags")));
    p.requiredTags = splitTags(qs(getOr(def, "RequiredPortTags")));
    if (const Node types = find(def, "Types")) {
        for (const Node t : children(types)) {
            if (enh::tag(t) != "SItemPortDefTypes")
                continue;
            PortType pt;
            pt.type = qs(getOr(t, "Type"));
            for (const Node e : iter(t, "Enum"))
                if (const QString v = qs(getOr(e, "value")); !v.isEmpty())
                    pt.subTypes << v;
            if (!pt.type.isEmpty())
                p.types.push_back(std::move(pt));
        }
    }
    return p;
}

void RefIndex::add(const QStringList &files)
{
    static const QRegularExpression ref(QStringLiteral("__ref=\"([0-9a-f-]{36})\""));
    for (const QString &file : files) {
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QString head = QString::fromUtf8(f.read(4096));
        if (const QRegularExpressionMatch m = ref.match(head); m.hasMatch())
            files_.insert(m.captured(1), file);
    }
}

Manufacturers::Manufacturers(const enh::RecordStore &store, const missions::LocText &loc) : loc_(loc)
{
    files_.add(store.rglob(QStringLiteral("scitemmanufacturer")));
}

std::pair<QString, QString> Manufacturers::operator()(const QString &guid)
{
    if (guid.isEmpty() || guid == qs(enh::kNullUuid))
        return {};
    if (const auto it = cache_.constFind(guid); it != cache_.cend())
        return *it;
    std::pair<QString, QString> m;
    if (const QString file = files_.file(guid); !file.isEmpty())
        if (const enh::XmlDoc doc = enh::XmlDoc::load(file)) {
            const Node root = doc.root();
            m.second = qs(getOr(root, "Code"));
            m.first = loc_(qs(getOr(find(root, "Localization"), "Name")));
            if (m.first.isEmpty())
                m.first = m.second;
        }
    cache_.insert(guid, m);
    return m;
}

namespace {

bool same(const QString &a, QLatin1StringView b)
{
    return a.compare(b, Qt::CaseInsensitive) == 0;
}

QStringView bareTag(const QString &tag)
{
    return tag.startsWith(u'$') ? QStringView(tag).sliced(1) : QStringView(tag);
}

bool typeMatches(const PortType &t, const Fitting &item)
{
    if (t.type.compare(item.type, Qt::CaseInsensitive) == 0) {
        if (t.subTypes.isEmpty() || item.subType.isEmpty() || same(item.subType, "UNDEFINED"_L1))
            return true;
        for (const QString &s : t.subTypes)
            if (s.compare(item.subType, Qt::CaseInsensitive) == 0)
                return true;
        return false;
    }
    if (same(t.type, "WeaponGun"_L1) && same(item.type, "Turret"_L1) && same(item.subType, "GunTurret"_L1))
        return true;
    if ((same(t.type, "WeaponMining"_L1) && same(item.type, "UtilityTurret"_L1)) ||
        (same(t.type, "UtilityTurret"_L1) && same(item.type, "WeaponMining"_L1)))
        return true;
    return same(t.type, "Turret"_L1) && t.subTypes.isEmpty() &&
           hasTag(item.tags, QStringLiteral("weaponMountUsable"));
}

}

bool hasTag(const QStringList &tags, const QString &tag)
{
    const QStringView want = bareTag(tag);
    return std::any_of(tags.begin(), tags.end(),
                       [&](const QString &t) { return bareTag(t).compare(want, Qt::CaseInsensitive) == 0; });
}

bool accepts(const Port &port, const Fitting &item, const QStringList &hostTags)
{
    if (port.maxSize > 0 && (item.size < port.minSize || item.size > port.maxSize))
        return false;
    if (!port.types.empty() && std::none_of(port.types.begin(), port.types.end(),
                                            [&](const PortType &t) { return typeMatches(t, item); }))
        return false;
    for (const QString &tag : item.requiredTags)
        if (!hasTag(port.portTags, tag) && !hasTag(hostTags, tag))
            return false;
    for (const QString &tag : port.requiredTags)
        if (!hasTag(item.tags, tag))
            return false;
    return true;
}

}
