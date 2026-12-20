#include "core/fps/Kit.h"

#include <QCollator>
#include <QSet>

#include <algorithm>

namespace core::fps {

namespace {

struct ArmorSlotDef
{
    const char *key;
    const char *port;
    Kind kind;
    int depth;
};

// The port each armor slot hangs from, and how far out it sits: an outer
// piece's carry ports cover an inner piece's ports of the same name.
constexpr ArmorSlotDef kArmor[] = {
    {"undersuit", "Armor_Undersuit", Kind::Undersuit, 1},
    {"helmet", "Armor_Helmet", Kind::Helmet, 2},
    {"core", "Armor_Torso", Kind::Core, 2},
    {"arms", "Armor_Arms", Kind::Arms, 2},
    {"legs", "Armor_Legs", Kind::Legs, 2},
    {"backpack", "backpack", Kind::Backpack, 3},
};

QString key(const QString &path)
{
    return path.toLower();
}

bool accepts(const Port &port, std::initializer_list<const char *> types)
{
    return std::any_of(port.types.begin(), port.types.end(), [&](const loadout::PortType &t) {
        return std::any_of(types.begin(), types.end(), [&](const char *want) {
            return t.type.compare(QLatin1StringView(want), Qt::CaseInsensitive) == 0;
        });
    });
}

bool acceptsSub(const Port &port, const char *type, const char *subType)
{
    return std::any_of(port.types.begin(), port.types.end(), [&](const loadout::PortType &t) {
        return t.type.compare(QLatin1StringView(type), Qt::CaseInsensitive) == 0 &&
               (t.subTypes.isEmpty() || t.subTypes.contains(QLatin1StringView(subType), Qt::CaseInsensitive));
    });
}

bool isArmorPort(const QString &name)
{
    return std::any_of(std::begin(kArmor), std::end(kArmor), [&](const ArmorSlotDef &d) {
        return name.compare(QLatin1StringView(d.port), Qt::CaseInsensitive) == 0;
    });
}

bool isCarryPort(const Port &port)
{
    if (port.maxSize <= 0 || port.hidden || isArmorPort(port.name) ||
        port.name.startsWith(u"helmethook", Qt::CaseInsensitive))
        return false;
    return accepts(port,
                   {"WeaponPersonal", "WeaponAttachment", "FPS_Consumable", "FPS_Deployable", "Gadget"});
}

bool isAttachmentPort(const Port &port)
{
    return port.maxSize > 0 && accepts(port, {"WeaponAttachment", "Light"});
}

bool isMagazinePort(const Port &port)
{
    return acceptsSub(port, "WeaponAttachment", "Magazine");
}

// Primary weapons, then the sidearm, magazines, grenades, gadgets and pens.
int carryRank(const Port &port)
{
    if (acceptsSub(port, "WeaponPersonal", "Medium") || acceptsSub(port, "WeaponPersonal", "Large"))
        return 0;
    if (acceptsSub(port, "WeaponPersonal", "Small"))
        return 1;
    if (isMagazinePort(port))
        return 2;
    if (acceptsSub(port, "WeaponPersonal", "Grenade") || acceptsSub(port, "WeaponPersonal", "Rocket"))
        return 3;
    if (accepts(port, {"Gadget"}))
        return 4;
    if (accepts(port, {"FPS_Consumable"}))
        return 5;
    return 6;
}

Port undersuitPort()
{
    Port p;
    p.name = QStringLiteral("Armor_Undersuit");
    p.types.push_back({QStringLiteral("Char_Armor_Undersuit"), {}});
    return p;
}

int armorIndex(const QString &path)
{
    for (int i = 0; i < int(std::size(kArmor)); ++i)
        if (path.compare(QLatin1StringView(kArmor[i].key), Qt::CaseInsensitive) == 0)
            return i;
    return -1;
}

int kindRank(Kind k)
{
    return static_cast<int>(k);
}

}

QString groupOf(const Slot &slot)
{
    if (slot.armor)
        return QStringLiteral("armor");
    if (!slot.parent.isEmpty())
        return QStringLiteral("weapons");
    switch (carryRank(slot.port)) {
    case 0:
    case 1:
        return QStringLiteral("weapons");
    case 2:
        return QStringLiteral("ammo");
    case 3:
        return QStringLiteral("throwables");
    case 5:
        return QStringLiteral("medical");
    default:
        return QStringLiteral("utility");
    }
}

bool takesMagazines(const Slot &slot)
{
    return isMagazinePort(slot.port);
}

const QStringList &armorSlots()
{
    static const QStringList keys = [] {
        QStringList out;
        for (const ArmorSlotDef &d : kArmor)
            out << QString::fromLatin1(d.key);
        return out;
    }();
    return keys;
}

const Item *Kit::item(const QString &path) const
{
    return items_.value(key(path));
}

std::vector<Slot> Kit::layout() const
{
    std::vector<Slot> out;
    struct Provider
    {
        QString key;
        const Item *item;
        int depth;
    };
    std::vector<Provider> providers;
    for (const ArmorSlotDef &def : kArmor) {
        const QString slotKey = QString::fromLatin1(def.key);
        Slot s;
        s.path = slotKey;
        s.armor = true;
        if (def.kind == Kind::Undersuit) {
            s.port = undersuitPort();
        } else {
            const Provider *best = nullptr;
            const Port *found = nullptr;
            for (const Provider &p : providers) {
                if (p.depth >= def.depth || (best && best->depth >= p.depth))
                    continue;
                for (const Port &port : p.item->ports)
                    if (port.name.compare(QLatin1StringView(def.port), Qt::CaseInsensitive) == 0) {
                        best = &p;
                        found = &port;
                        break;
                    }
            }
            if (!found)
                continue;
            s.port = *found;
            s.provider = best->key;
        }
        s.item = item(slotKey);
        if (s.item)
            providers.push_back({slotKey, s.item, def.depth});
        out.push_back(std::move(s));
    }

    struct Mount
    {
        Port port;
        QString provider;
        int depth;
    };
    QHash<QString, Mount> mounts;
    QStringList order;
    for (const Provider &p : providers)
        for (const Port &port : p.item->ports) {
            if (!isCarryPort(port))
                continue;
            const QString k = key(port.name);
            const auto it = mounts.find(k);
            if (it == mounts.end()) {
                mounts.insert(k, {port, p.key, p.depth});
                order << k;
            } else if (p.depth > it->depth) {
                *it = {port, p.key, p.depth};
            }
        }
    QCollator collator;
    collator.setNumericMode(true);
    std::stable_sort(order.begin(), order.end(), [&](const QString &a, const QString &b) {
        const int ra = carryRank(mounts[a].port), rb = carryRank(mounts[b].port);
        return ra != rb ? ra < rb : collator.compare(a, b) < 0;
    });
    for (const QString &k : std::as_const(order)) {
        const Mount &m = mounts[k];
        Slot s;
        s.path = m.port.name;
        s.provider = m.provider;
        s.port = m.port;
        s.item = item(s.path);
        const Item *held = s.item;
        out.push_back(std::move(s));
        if (!held || held->kind != Kind::Weapon)
            continue;
        for (const Port &port : held->ports) {
            if (!isAttachmentPort(port))
                continue;
            Slot a;
            a.path = m.port.name + u'/' + port.name;
            a.parent = m.port.name;
            a.port = port;
            a.item = item(a.path);
            out.push_back(std::move(a));
        }
    }
    return out;
}

std::optional<Slot> Kit::slot(const QString &path) const
{
    for (Slot &s : layout())
        if (s.path.compare(path, Qt::CaseInsensitive) == 0)
            return std::move(s);
    return std::nullopt;
}

void Kit::prune()
{
    for (bool changed = true; changed;) {
        changed = false;
        QHash<QString, Port> present;
        for (const Slot &s : layout())
            present.insert(key(s.path), s.port);
        for (auto it = items_.begin(); it != items_.end();) {
            const auto p = present.constFind(it.key());
            if (p == present.cend() || !fits(*p, **it)) {
                it = items_.erase(it);
                changed = true;
            } else {
                ++it;
            }
        }
    }
}

bool Kit::setItem(const QString &path, const QString &itemId, bool defaults)
{
    if (!catalog_)
        return false;
    const std::optional<Slot> s = slot(path);
    if (!s)
        return false;
    const QString k = key(s->path);
    const auto dropChildren = [&] {
        for (auto it = items_.begin(); it != items_.end();)
            it = it.key().startsWith(k + u'/') ? items_.erase(it) : std::next(it);
    };
    if (itemId.isEmpty()) {
        items_.remove(k);
        dropChildren();
        prune();
        return true;
    }
    const Item *chosen = catalog_->item(itemId);
    if (!chosen || !fits(s->port, *chosen))
        return false;
    if (items_.value(k) != chosen)
        dropChildren();
    items_.insert(k, chosen);
    if (defaults && chosen->kind == Kind::Weapon)
        for (const LoadoutEntry &e : chosen->loadout) {
            const Item *byName = e.item.isEmpty() ? nullptr : catalog_->item(e.item);
            const Item *byRef = e.refItem.isEmpty() ? nullptr : catalog_->item(e.refItem);
            const Item *part = byName ? byName : byRef;
            if (!part)
                continue;
            const auto port = std::find_if(chosen->ports.begin(), chosen->ports.end(), [&](const Port &p) {
                return p.name.compare(e.port, Qt::CaseInsensitive) == 0;
            });
            if (port != chosen->ports.end() && isAttachmentPort(*port) && fits(*port, *part))
                items_.insert(key(s->path + u'/' + port->name), part);
        }
    prune();
    return true;
}

std::vector<const Item *> Kit::compatible(const QString &path) const
{
    std::vector<const Item *> out;
    const std::optional<Slot> s = slot(path);
    if (!s || !catalog_)
        return out;
    QHash<QString, const Item *> byName;
    for (const Item &candidate : catalog_->items) {
        const bool current = &candidate == s->item;
        if (!current && (!candidate.listed || !fits(s->port, candidate)))
            continue;
        const QString name = candidate.name.toLower() + u'|' + QString::number(candidate.size);
        const Item *&kept = byName[name];
        if (!kept || current || (kept != s->item && candidate.id.size() < kept->id.size()))
            kept = &candidate;
    }
    // A skin has its plain item's stats, so it is listed only while fitted.
    for (const Item *i : std::as_const(byName))
        if (i == s->item || !isSkin(*i))
            out.push_back(i);
    std::stable_sort(out.begin(), out.end(), [](const Item *a, const Item *b) {
        if (a->kind != b->kind)
            return kindRank(a->kind) < kindRank(b->kind);
        if (const int c = a->name.localeAwareCompare(b->name); c != 0)
            return c < 0;
        return a->id < b->id;
    });
    return out;
}

int Kit::fillMagazines()
{
    std::vector<const Item *> magazines;
    const std::vector<Slot> all = layout();
    for (const Slot &s : all) {
        if (s.parent.isEmpty() || !s.item || s.item->kind != Kind::Magazine)
            continue;
        if (std::find(magazines.begin(), magazines.end(), s.item) == magazines.end())
            magazines.push_back(s.item);
    }
    if (magazines.empty())
        return 0;
    int filled = 0;
    std::size_t next = 0;
    for (const Slot &s : all) {
        if (!s.parent.isEmpty() || s.armor || s.item || !isMagazinePort(s.port))
            continue;
        for (std::size_t tries = 0; tries < magazines.size(); ++tries) {
            const Item *mag = magazines[(next + tries) % magazines.size()];
            if (!fits(s.port, *mag))
                continue;
            items_.insert(key(s.path), mag);
            next = (next + tries + 1) % magazines.size();
            ++filled;
            break;
        }
    }
    return filled;
}

QList<QPair<QString, QString>> Kit::entries() const
{
    QList<QPair<QString, QString>> out;
    for (const Slot &s : layout())
        if (s.item)
            out.append({s.path, s.item->id});
    return out;
}

int Kit::apply(const QList<QPair<QString, QString>> &entries)
{
    items_.clear();
    QList<QPair<QString, QString>> sorted = entries;
    const auto rank = [](const QString &path) {
        const int armor = armorIndex(path);
        if (armor >= 0)
            return armor;
        return path.contains(u'/') ? 100 : 50;
    };
    std::stable_sort(sorted.begin(), sorted.end(),
                     [&](const auto &a, const auto &b) { return rank(a.first) < rank(b.first); });
    int skipped = 0;
    for (const auto &[path, id] : std::as_const(sorted))
        if (!id.isEmpty() && !setItem(path, id, false))
            ++skipped;
    return skipped;
}

}
