#include "core/enhancements/Lookups.h"

#include "core/text/PyFormat.h"
#include "core/text/PyText.h"

#include <QSet>

#include <array>
#include <cmath>

namespace core::enh {

namespace {

QSet<QString> relativeParts(const RecordStore &store, const QString &path)
{
    QString rel = path.mid(store.recordsDir().size());
    while (rel.startsWith(u'/'))
        rel.remove(0, 1);
    QSet<QString> parts;
    for (const auto segments = rel.split(u'/', Qt::SkipEmptyParts); const QString &p : segments)
        parts.insert(p.toLower());
    return parts;
}

std::string_view lstripAt(std::string_view s)
{
    while (!s.empty() && s.front() == '@')
        s.remove_prefix(1);
    return s;
}

}

RecordLookup buildAmmoLookup(const RecordStore &store, const QString &relDir)
{
    RecordLookup lookup;
    if (!store.dirExists(relDir))
        return lookup;
    store.forEachDoc(store.indexRglob(relDir), [&](const QString &file, XmlDoc &doc) {
        if (!doc)
            return;
        const Node root = doc.root();
        const std::string_view ref = getOr(root, "__ref");
        lookup.byId.insert(ref.empty() ? fileStem(file) : qs(ref), root);
        lookup.docs.push_back(std::move(doc));
    });
    return lookup;
}

ScitemLookups buildScitemLookups(const RecordStore &store, const Loc &loc,
                                 const tags::TagConfig *componentsConfig)
{
    ScitemLookups out;
    const QString scitem = QStringLiteral("entities/scitem");
    if (!store.dirExists(scitem))
        return out;
    const std::optional<tags::TagConfig> miningCfg = miningLaserTagConfig(componentsConfig);
    static const std::array<std::pair<const char *, const char *>, 5> subdirTypes = {{
        {"shieldgenerator", "Shield Generator"},
        {"cooler", "Cooler"},
        {"powerplant", "Power Plant"},
        {"quantumdrive", "Quantum Drive"},
        {"radar", "Radar"},
    }};
    static const QRegularExpression typeless(QStringLiteral(R"(^\[S\d)"));

    // What one item file says, read on a worker thread; the lookups are filled in file order.
    struct Item
    {
        XmlDoc doc;
        QString ref, entityName;
        std::optional<std::pair<QString, QString>> magazine;
        std::optional<QString> nameKey;
        QString descKey;
    };
    const QStringList files = store.indexRglob(scitem);
    forEachInOrder(
        std::size_t(files.size()),
        [&](std::size_t i) {
            Item item;
            const QString &file = files[qsizetype(i)];
            item.doc = store.load(file);
            if (!item.doc)
                return item;
            const Node root = item.doc.root();
            item.ref = qs(getOr(root, "__ref"));
            const std::string_view rootTag = tag(root);
            item.entityName =
                rootTag.find('.') != std::string_view::npos ? lastDotPart(rootTag) : fileStem(file);
            bool foundMag = false;
            bool foundName = false;
            bool foundDesc = false;
            forEachElement(root, [&](Node el) {
                if (!foundMag && polyType(el) == "SAmmoContainerComponentParams") {
                    const std::string_view ammoRef = getOr(el, "ammoParamsRecord");
                    if (!ammoRef.empty() && ammoRef != kNullUuid)
                        item.magazine = {qs(ammoRef), qs(getOr(el, "maxAmmoCount"))};
                    foundMag = true;
                }
                if (!foundName) {
                    if (const std::string_view name = getOr(el, "Name"); name.starts_with('@')) {
                        item.nameKey = qs(lstripAt(name));
                        foundName = true;
                    }
                }
                if (!foundDesc) {
                    const std::string_view desc = getOr(el, "Description");
                    if (desc.starts_with('@') && !isSentinelLocRef(desc)) {
                        item.descKey = qs(lstripAt(desc));
                        foundDesc = true;
                    }
                }
                return !(foundMag && foundName && foundDesc);
            });
            return item;
        },
        [&](std::size_t i, const Item &item) {
            if (!item.doc)
                return;
            const QString &file = files[qsizetype(i)];
            const Node root = item.doc.root();
            const QString &ref = item.ref;
            if (item.magazine)
                out.magazines.insert(item.entityName, {item.magazine->first, item.magazine->second});
            std::optional<QString> displayName;
            if (item.nameKey) {
                const QString *value = loc.find(*item.nameKey);
                displayName = value ? *value : *item.nameKey;
                if (!ref.isEmpty())
                    out.entityNames.insert(ref, *displayName);
            }
            if (displayName && !displayName->isEmpty())
                out.entityNamesByFilename.insert(fileStem(file).toLower(), *displayName);

            if (ref.isEmpty() || item.descKey.isEmpty())
                return;
            const QString desc = loc.value(item.descKey);
            const QSet<QString> parts = relativeParts(store, file);
            const bool inWeapons = parts.contains(QStringLiteral("weapons"));
            const bool miningLaser = inWeapons && findDescendant(root, "SEntityComponentMiningLaserParams");
            if (desc.isEmpty() || (inWeapons && !miningLaser))
                return;
            QString tag;
            if (miningLaser) {
                tag = miningLaserComponentTag(desc, root, miningCfg);
            } else {
                QString compType;
                for (const auto &[subdir, type] : subdirTypes)
                    if (parts.contains(QString::fromLatin1(subdir))) {
                        compType = QString::fromLatin1(type);
                        break;
                    }
                tag = componentNameTag(desc, root, componentsConfig, compType);
                if (tag.isEmpty())
                    tag = bareTypeTagFromDesc(desc, componentsConfig);
            }
            if (!tag.isEmpty() && !typeless.match(tag).hasMatch())
                out.entityNameTags.insert(ref, tag);
        });
    return out;
}

RecordLookup buildControllerLookup(const RecordStore &store)
{
    RecordLookup lookup;
    const QString dir = QStringLiteral("entities/scitem/ships/controller");
    store.forEachDoc(
        store.glob(dir, QStringLiteral("controller_flight_*.xml")), [&](const QString &file, XmlDoc &doc) {
            if (!doc)
                return;
            const QString shipClass = fileStem(file).mid(int(std::string_view("controller_flight_").size()));
            lookup.byId.insert(shipClass.toLower(), doc.root());
            lookup.docs.push_back(std::move(doc));
        });
    return lookup;
}

RecordLookup buildArmorLookup(const RecordStore &store)
{
    RecordLookup lookup;
    store.forEachDoc(store.glob(QStringLiteral("entities/scitem/ships/armor"), QStringLiteral("*.xml")),
                     [&](const QString &file, XmlDoc &doc) {
                         if (!doc)
                             return;
                         lookup.byId.insert(recordClassName(doc.root(), fileStem(file)).toLower(),
                                            doc.root());
                         lookup.docs.push_back(std::move(doc));
                     });
    return lookup;
}

QHash<QString, qint64> buildReputationLookup(const RecordStore &store)
{
    QHash<QString, qint64> out;
    store.forEachDoc(store.rglob(QStringLiteral("reputation/rewards/missionrewards_reputation")),
                     [&](const QString &, const XmlDoc &doc) {
                         if (!doc)
                             return;
                         const std::string_view uuid = getOr(doc.root(), "__ref");
                         const std::string_view amount = getOr(doc.root(), "reputationAmount");
                         if (uuid.empty() || amount.empty())
                             return;
                         if (const std::optional<double> v = toFloat(amount); v && std::isfinite(*v))
                             out.insert(qs(uuid), qint64(std::trunc(*v)));
                     });
    return out;
}

Standings buildStandings(const RecordStore &store, const Loc &englishLoc)
{
    Standings out;
    static const QRegularExpression trackRe(QStringLiteral(R"(^Rep(?:Standing|Scope)_([A-Za-z]+)_)"));
    store.forEachDoc(store.rglob(QStringLiteral("reputation/standings")),
                     [&](const QString &, const XmlDoc &doc) {
                         if (!doc)
                             return;
                         const std::string_view uuid = getOr(doc.root(), "__ref");
                         const std::string_view display = getOr(doc.root(), "displayName");
                         if (uuid.empty() || !display.starts_with('@'))
                             return;
                         const QString key = qs(lstripAt(display));
                         const QString id = qs(uuid);
                         if (const QString rank = englishLoc.value(key); !rank.isEmpty())
                             out.ranks.insert(id, rank);
                         if (const QRegularExpressionMatch m = trackRe.match(key); m.hasMatch()) {
                             const QString family = m.captured(1);
                             QString track = englishLoc.value(QStringLiteral("RepScope_%1_Name").arg(family));
                             if (track.isEmpty())
                                 track = englishLoc.value(QStringLiteral("RepScope_%1_Name,P").arg(family));
                             out.tracks.insert(id, track.isEmpty() ? family : track);
                         }
                     });
    return out;
}

}
