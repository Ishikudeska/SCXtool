#include "core/fps/Catalog.h"

#include "core/enhancements/Common.h"
#include "core/enhancements/RecordStore.h"
#include "core/loadout/Parse.h"
#include "core/missions/Places.h"
#include "core/util/OrderedParallel.h"

#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <cmath>

namespace core::fps {

using namespace Qt::StringLiterals;

using enh::children;
using enh::find;
using enh::findDescendant;
using enh::get;
using enh::getOr;
using enh::iter;
using enh::Node;
using enh::qs;
using enh::XmlDoc;
using loadout::parse::damageIn;
using loadout::parse::num;
using loadout::parse::RefIndex;
using loadout::parse::splitTags;

namespace {

constexpr const char *kItemDirs[] = {
    "entities/scitem/characters/human/armor",
    "entities/scitem/characters/human/starwear",
    "entities/scitem/weapons/fps_weapons",
    "entities/scitem/weapons/magazines",
    "entities/scitem/weapons/weapon_modifier",
    "entities/scitem/weapons/throwable",
    "entities/scitem/weapons/melee",
    "entities/scitem/weapons/devices",
    "entities/scitem/consumables",
    "entities/scitem/fps_devices",
};

const QSet<QString> &wantedTypes()
{
    static const QSet<QString> types = {
        QStringLiteral("Char_Armor_Undersuit"),
        QStringLiteral("Char_Armor_Helmet"),
        QStringLiteral("Char_Armor_Torso"),
        QStringLiteral("Char_Armor_Arms"),
        QStringLiteral("Char_Armor_Legs"),
        QStringLiteral("Char_Armor_Backpack"),
        QStringLiteral("WeaponPersonal"),
        QStringLiteral("WeaponAttachment"),
        QStringLiteral("Light"),
        QStringLiteral("FPS_Consumable"),
        QStringLiteral("FPS_Deployable"),
        QStringLiteral("Gadget"),
    };
    return types;
}

// Records that exist for AI, props, tests or cinematics rather than for players.
bool unlisted(const QString &id)
{
    static const QRegularExpression notForPlayers(
        QStringLiteral(
            "(^|_)(test|template|dev|prop|ai|npc|nodraw|dummy|placeholder|fakeoptic|tutorial|s42|cine|"
            "mannequin)(_|$)"),
        QRegularExpression::CaseInsensitiveOption);
    return notForPlayers.match(id).hasMatch();
}

Damage damageSum(Node damageParent)
{
    Damage d;
    for (const Node info : iter(damageParent, "DamageInfo"))
        d += loadout::parse::damageOf(info);
    return d;
}

Damage resistanceOf(Node damageResistance)
{
    Damage d{1, 1, 1, 1, 1, 1};
    if (!damageResistance)
        return d;
    const std::pair<const char *, double *> fields[] = {
        {"PhysicalResistance", &d.physical},       {"EnergyResistance", &d.energy},
        {"DistortionResistance", &d.distortion},   {"ThermalResistance", &d.thermal},
        {"BiochemicalResistance", &d.biochemical}, {"StunResistance", &d.stun},
    };
    for (const auto &[tag, value] : fields)
        if (const Node n = find(damageResistance, tag))
            *value = num(n, "Multiplier", 1);
    return d;
}

double microScu(Node capacity)
{
    if (!capacity)
        return 0;
    if (const Node n = findDescendant(capacity, "SMicroCargoUnit"))
        return num(n, "microSCU");
    if (const Node n = findDescendant(capacity, "SCentiCargoUnit"))
        return num(n, "centiSCU") * 1e4;
    if (const Node n = findDescendant(capacity, "SStandardCargoUnit"))
        return num(n, "standardCargoUnits") * 1e6;
    return 0;
}

QString bodyPartKey(const QString &stat)
{
    return stat.startsWith(u"Health") ? stat.mid(6) : stat;
}

QString stripBrackets(QString s)
{
    s = s.trimmed();
    if (s.startsWith(u'[') && s.endsWith(u']'))
        s = s.mid(1, s.size() - 2).trimmed();
    return s;
}

class Builder
{
public:
    Builder(const CatalogSources &sources, const enh::RecordStore &store);

    void addBody();
    void addAmmo();
    void addItems(const std::atomic<bool> *cancel);
    Catalog take() { return std::move(catalog_); }

private:
    void addItem(const QString &file, Node root);
    std::optional<WeaponData> weapon(Node root);
    std::optional<FireMode> fireMode(Node action);
    std::optional<FireMode> beamMode(Node action);
    QString modeName(Node action, Node inner, const QString &fallback);
    std::optional<Modifier> modifier(Node root);
    ArmorData armor(Node root);
    double storage(Node root);

    const enh::RecordStore &store_;
    missions::LocText loc_;
    loadout::parse::Manufacturers manufacturer_;
    QHash<QString, std::pair<QString, Damage>> resistances_;
    QHash<QString, QString> bodyParts_;
    RefIndex containers_;
    QSet<QString> seen_;
    Catalog catalog_;
};

Builder::Builder(const CatalogSources &sources, const enh::RecordStore &store)
    : store_(store), loc_(*sources.loc), manufacturer_(store, loc_)
{
    containers_.add(store, store.rglob(QStringLiteral("inventorycontainers/armor")));
}

void Builder::addBody()
{
    Body &body = catalog_.body;
    for (const QString &file : store_.rglob(QStringLiteral("damage"))) {
        const XmlDoc doc = store_.load(file);
        if (!doc || !enh::tag(doc.root()).starts_with("DamageResistanceMacro."))
            continue;
        const Node root = doc.root();
        const QString name = enh::recordClassName(root, enh::fileStem(file));
        const Damage resistance = resistanceOf(find(root, "damageResistance"));
        resistances_.insert(qs(getOr(root, "__ref")), {name, resistance});
        body.resistances.insert(name.toLower(), resistance);
    }
    for (const QString &file : store_.rglob(QStringLiteral("actorhealthcomponent/bodymapping/bodypart"))) {
        const XmlDoc doc = store_.load(file);
        if (doc)
            bodyParts_.insert(qs(getOr(doc.root(), "__ref")),
                              bodyPartKey(qs(getOr(doc.root(), "partHealthStat"))));
    }
    QHash<QString, std::pair<double, double>> multipliers;
    for (const QString &file : store_.rglob(QStringLiteral("actorhealthcomponent/healthconfig"))) {
        const XmlDoc doc = store_.load(file);
        if (!doc || enh::recordClassName(doc.root(), enh::fileStem(file))
                            .compare(u"HealthConfig_Player", Qt::CaseInsensitive) != 0)
            continue;
        for (const Node config : iter(find(doc.root(), "bodyPartConfigs"), "BodyPartConfig")) {
            const std::pair<double, double> m{num(config, "damageMultiplier", 1),
                                              num(config, "nakedDamageMultiplier", 1)};
            for (const Node ref : iter(find(config, "bodyParts"), "Reference"))
                if (const QString key = bodyParts_.value(qs(getOr(ref, "value"))); !key.isEmpty())
                    multipliers.insert(key, m);
        }
    }
    for (const QString &file : store_.rglob(QStringLiteral("actorstatuscomponent"))) {
        const XmlDoc doc = store_.load(file);
        if (!doc || enh::recordClassName(doc.root(), enh::fileStem(file))
                            .compare(u"PlayerStatus", Qt::CaseInsensitive) != 0)
            continue;
        const Node root = doc.root();
        for (const Node t : iter(find(root, "speedThresholds"), "SpeedThreshold"))
            body.speed.push_back({num(t, "inventoryWeight"), num(t, "speedFactor", 1)});
        std::sort(body.speed.begin(), body.speed.end());
        for (const Node stat : iter(find(root, "actorStats"), "ActorStatData")) {
            const QString type = qs(getOr(stat, "statType"));
            if (!type.startsWith(u"Health"))
                continue;
            const double max = num(stat, "maximumStatValue");
            if (type == u"HealthPool") {
                body.pool = max;
                continue;
            }
            BodyPart part;
            part.key = bodyPartKey(type);
            part.health = max;
            const auto m = multipliers.value(part.key, {1, 1});
            part.multiplier = m.first;
            part.nakedMultiplier = m.second;
            body.parts.push_back(part);
        }
        break;
    }
    catalog_.hasArmorData = !resistances_.isEmpty() && body.pool > 0;
}

void Builder::addAmmo()
{
    for (const QString &file : store_.rglob(QStringLiteral("ammoparams/fps"))) {
        const XmlDoc doc = store_.load(file);
        if (!doc)
            continue;
        const Node root = doc.root();
        Ammo a;
        a.id = enh::recordClassName(root, enh::fileStem(file));
        a.speed = num(root, "speed");
        a.lifetime = num(root, "lifetime");
        if (const Node phys = findDescendant(root, "SEntityParticlePhysicsControllerParams")) {
            a.gravity = getOr(phys, "disableGravity") != "1";
            a.drag = num(phys, "airResistance");
        }
        Node projectile;
        for (const Node c : children(find(root, "projectileParams"))) {
            projectile = c;
            break;
        }
        if (projectile) {
            a.damage = damageSum(find(projectile, "damage"));
            if (const Node drop = find(projectile, "damageDropParams/BulletDamageDropParams")) {
                a.dropStart = damageIn(find(drop, "damageDropMinDistance"));
                a.dropPerMetre = damageIn(find(drop, "damageDropPerMeter"));
                a.dropFloor = damageIn(find(drop, "damageDropMinDamage"));
            }
            if (const Node blast =
                    find(projectile, "detonationParams/ProjectileDetonationParams/explosionParams")) {
                a.explosion = damageIn(find(blast, "damage"));
                a.explosionRadius = num(blast, "maxRadius");
            }
            a.penetration = num(find(projectile, "penetrationParams"), "basePenetrationDistance");
        }
        catalog_.ammo.insert(qs(getOr(root, "__ref")), a);
    }
}

std::optional<FireMode> Builder::fireMode(Node action)
{
    const auto isCore = [](std::string_view t) {
        return t == "SWeaponActionFireRapidParams" || t == "SWeaponActionFireSingleParams" ||
               t == "SWeaponActionFireBurstParams";
    };
    Node core;
    enh::forEachElement(action, [&](Node el) {
        if (!isCore(enh::tag(el)))
            return true;
        core = el;
        return false;
    });
    if (!core)
        return beamMode(action);
    FireMode m;
    const std::string_view coreTag = enh::tag(core);
    m.kind = coreTag == "SWeaponActionFireRapidParams"   ? QStringLiteral("Rapid")
             : coreTag == "SWeaponActionFireBurstParams" ? QStringLiteral("Burst")
                                                         : QStringLiteral("Single");
    m.name = modeName(action, core, m.kind);
    m.fireRate = num(core, "fireRate");
    if (m.kind == u"Burst") {
        m.burst = std::max(1, int(num(core, "shotCount", 1)));
        m.burstCooldown = num(core, "cooldownTime");
    }
    if (enh::tag(action) == "SWeaponActionFireChargedParams") {
        m.kind = QStringLiteral("Charge");
        m.chargeTime = num(action, "chargeTime");
        m.chargeCooldown = num(action, "cooldownTime");
        if (const Node full = find(action, "maxChargeModifier")) {
            m.chargeDamage = num(full, "damageMultiplier", 1);
            if (const int shots = int(num(full, "burstShots")); shots > 0 && m.burst > 0)
                m.burst = shots;
        }
    }
    if (const Node launcher = findDescendant(core, "SProjectileLauncher")) {
        m.pellets = std::max(1, int(num(launcher, "pelletCount", 1)));
        m.damageMultiplier = num(launcher, "damageMultiplier", 1);
        m.ammoCost = std::max(1.0, num(launcher, "ammoCost", 1));
        if (const Node spread = find(launcher, "spreadParams")) {
            m.spreadMin = num(spread, "min");
            m.spreadMax = num(spread, "max");
        }
    }
    return m;
}

QString Builder::modeName(Node action, Node inner, const QString &fallback)
{
    for (const Node n : {action, inner}) {
        const QString ref = qs(getOr(n, "localisedName"));
        if (QString text = ref.startsWith(u'@') ? loc_(ref) : QString(); !text.isEmpty())
            return stripBrackets(text);
    }
    if (QString name = qs(getOr(action, "name")); !name.isEmpty())
        return name;
    return fallback;
}

std::optional<FireMode> Builder::beamMode(Node action)
{
    Node beam;
    enh::forEachElement(action, [&](Node el) {
        if (enh::tag(el) != "SWeaponActionFireBeamParams")
            return true;
        beam = el;
        return false;
    });
    const Damage dps = beam ? damageSum(find(beam, "damagePerSecond")) : Damage();
    if (dps.total() <= 0)
        return std::nullopt;
    FireMode m;
    m.kind = QStringLiteral("Beam");
    m.name = modeName(action, beam, m.kind);
    m.beamDps = dps;
    m.beamFull = num(beam, "fullDamageRange");
    m.beamZero = std::max(m.beamFull, num(beam, "zeroDamageRange"));
    m.beamDraw = num(beam, "maxEnergyDraw");
    if (const Node spread = find(beam, "spreadParams/SSpreadParams")) {
        m.spreadMin = num(spread, "min");
        m.spreadMax = num(spread, "max");
    }
    return m;
}

std::optional<WeaponData> Builder::weapon(Node root)
{
    const Node params = findDescendant(root, "SCItemWeaponComponentParams");
    if (!params)
        return std::nullopt;
    WeaponData w;
    for (const Node aim : children(find(params, "aimAction"))) {
        w.zoom = num(aim, "zoomScale", 1);
        w.adsTime = num(aim, "zoomTime");
        break;
    }
    for (const Node action : children(find(params, "fireActions")))
        if (auto m = fireMode(action))
            w.modes.push_back(std::move(*m));
    if (const Node container = findDescendant(root, "SAmmoContainerComponentParams")) {
        const QString ammo = qs(getOr(container, "ammoParamsRecord"));
        if (!ammo.isEmpty() && ammo != qs(enh::kNullUuid)) {
            w.ammo = ammo;
            w.capacity = int(num(container, "maxAmmoCount"));
        }
    }
    return w;
}

std::optional<Modifier> Builder::modifier(Node root)
{
    const Node params = findDescendant(root, "SWeaponModifierComponentParams");
    if (!params)
        return std::nullopt;
    Modifier m;
    if (const Node stats = find(params, "modifier/weaponStats")) {
        m.damage = num(stats, "damageMultiplier", 1);
        m.fireRate = num(stats, "fireRateMultiplier", 1);
        m.speed = num(stats, "projectileSpeedMultiplier", 1);
        m.sound = num(stats, "soundRadiusMultiplier", 1);
        if (const Node recoil = find(stats, "recoilModifier")) {
            m.recoil = num(recoil, "fireRecoilStrengthMultiplier", 1);
            if (m.recoil == 1)
                m.recoil = num(find(recoil, "aimRecoilModifier/shotKickMultiplier"), "y", 1);
        }
        if (const Node spread = find(stats, "spreadModifier")) {
            m.spreadMin = num(spread, "minMultiplier", 1);
            m.spreadMax = num(spread, "maxMultiplier", 1);
        }
        if (const Node aim = find(stats, "aimModifier")) {
            m.zoom = num(aim, "zoomScale");
            m.secondZoom = num(aim, "secondZoomScale");
            m.adsTime = num(aim, "zoomTimeScale", 1);
        }
    }
    if (const Node zero = find(params, "zeroingParams/SWeaponZeroingParams")) {
        m.zeroMax = num(zero, "maxRange");
        m.zeroStep = num(zero, "rangeIncrement");
    }
    return m;
}

ArmorData Builder::armor(Node root)
{
    ArmorData a;
    if (const Node suit = findDescendant(root, "SCItemSuitArmorParams")) {
        const auto it = resistances_.constFind(qs(getOr(suit, "damageResistance")));
        if (it != resistances_.cend()) {
            a.resistanceName = it->first;
            a.resistance = it->second;
        }
        for (const Node ref : iter(find(suit, "protectedBodyParts"), "Reference"))
            if (const QString key = bodyParts_.value(qs(getOr(ref, "value"))); !key.isEmpty())
                a.protects << key;
    }
    if (const Node clothing = findDescendant(root, "SCItemClothingParams")) {
        if (const Node t = find(clothing, "TemperatureResistance")) {
            a.tempMin = num(t, "MinResistance");
            a.tempMax = num(t, "MaxResistance");
            a.hasTemperature = a.tempMin != 0 || a.tempMax != 0;
        }
        if (const Node r = find(clothing, "RadiationResistance")) {
            a.radiation = num(r, "MaximumRadiationCapacity");
            a.radiationDissipation = num(r, "RadiationDissipationRate");
        }
    }
    return a;
}

double Builder::storage(Node root)
{
    const Node inv = findDescendant(root, "SCItemInventoryContainerComponentParams");
    if (!inv)
        return 0;
    const QString file = containers_.file(qs(getOr(inv, "containerParams")));
    if (file.isEmpty())
        return 0;
    const XmlDoc doc = store_.load(file);
    return doc ? microScu(findDescendant(doc.root(), "capacity")) : 0;
}

void Builder::addItems(const std::atomic<bool> *cancel)
{
    QStringList files;
    for (const char *dir : kItemDirs)
        files += store_.rglob(QLatin1StringView(dir));
    core::forEachInOrder(
        std::size_t(files.size()),
        [&](std::size_t i) -> XmlDoc {
            thread_local const QRegularExpression attachType(
                QStringLiteral("<AttachDef [^>]*?\\bType=\"([A-Za-z_]+)\"[^>]*?\\bSubType=\"([A-Za-z_]*)\""));
            const QString &file = files[qsizetype(i)];
            if (file.contains(u"/fps_weapons/dev/", Qt::CaseInsensitive))
                return {};
            const QByteArray bytes = store_.read(file);
            const QRegularExpressionMatch m = attachType.match(QString::fromUtf8(bytes.left(65536)));
            if (!m.hasMatch() || !wantedTypes().contains(m.captured(1)))
                return {};
            if (m.captured(1) == u"Light" && m.captured(2) != u"Weapon")
                return {};
            return XmlDoc::parse(std::string_view(bytes.constData(), std::size_t(bytes.size())));
        },
        [&](std::size_t i, const XmlDoc &doc) {
            if (cancel && cancel->load())
                return false;
            if (doc)
                addItem(files[qsizetype(i)], doc.root());
            return true;
        });
    if (cancel && cancel->load())
        return;
    for (std::size_t i = 0; i < catalog_.items.size(); ++i) {
        const Item &item = catalog_.items[i];
        catalog_.byId.insert(item.id.toLower(), int(i));
        if (!item.guid.isEmpty())
            catalog_.byGuid.insert(item.guid, int(i));
    }
    const auto resolve = [this](const auto &self, std::vector<LoadoutEntry> &entries) -> void {
        for (LoadoutEntry &e : entries) {
            if (e.refItem.startsWith(u'#')) {
                const auto it = catalog_.byGuid.constFind(e.refItem.mid(1));
                e.refItem = it == catalog_.byGuid.cend() ? QString() : catalog_.items[std::size_t(*it)].id;
            }
            self(self, e.children);
        }
    };
    for (Item &item : catalog_.items)
        resolve(resolve, item.loadout);
}

void Builder::addItem(const QString &file, Node root)
{
    const Node attach = findDescendant(root, "AttachDef");
    if (!attach)
        return;
    Item item;
    item.id = enh::recordClassName(root, enh::fileStem(file));
    if (seen_.contains(item.id.toLower()))
        return;
    seen_.insert(item.id.toLower());
    item.guid = qs(getOr(root, "__ref"));
    item.type = qs(getOr(attach, "Type"));
    item.subType = qs(getOr(attach, "SubType"));
    item.kind = kindOf(item.type, item.subType);
    item.size = int(num(attach, "Size"));
    item.grade = int(num(attach, "Grade"));
    item.tags = splitTags(qs(getOr(attach, "Tags")));
    item.requiredTags = splitTags(qs(getOr(attach, "RequiredTags")));
    const auto [mfr, code] = manufacturer_(qs(getOr(attach, "Manufacturer")));
    item.manufacturer = mfr;
    item.manufacturerCode = code;
    if (const Node l = find(attach, "Localization")) {
        item.name = loc_(qs(getOr(l, "Name")));
        const loadout::parse::Description d =
            loadout::parse::splitDescription(loc_(qs(getOr(l, "Description"))));
        item.description = d.prose;
        item.itemClass = d.header.value(QStringLiteral("Class"));
    }
    item.named = !item.name.isEmpty() && !item.name.startsWith(u'@');
    if (!item.named)
        item.name = loadout::parse::fallbackName(item.id);
    item.listed = item.named && !unlisted(item.id);

    enh::forEachElement(root, [&](Node el) {
        const std::string_view t = enh::tag(el);
        if (t != "SEntityRigidPhysicsControllerParams" && t != "SEntityPhysicsControllerParams")
            return true;
        if (const double m = num(el, "Mass"); m > 0) {
            item.mass = m;
            return false;
        }
        return true;
    });

    if (const Node container = findDescendant(root, "SItemPortContainerComponentParams"))
        for (const Node def : children(find(container, "Ports")))
            if (enh::tag(def) == "SItemPortDef")
                item.ports.push_back(loadout::parse::portFromItemDef(def, loc_));
    // Ports often leave their display name empty; the game names them by port.
    for (Port &p : item.ports)
        if (p.label.isEmpty())
            p.label = loc_(QStringLiteral("itemPort_") + p.name);
    if (const Node dl = findDescendant(root, "SEntityComponentDefaultLoadoutParams"))
        if (const Node l = find(dl, "loadout"))
            item.loadout = loadout::parse::parseLoadout(l);

    switch (item.kind) {
    case Kind::Weapon:
        item.weapon = weapon(root);
        break;
    case Kind::Optic:
    case Kind::Barrel:
    case Kind::Underbarrel:
        item.modifier = modifier(root);
        break;
    case Kind::Magazine:
        if (const Node c = findDescendant(root, "SAmmoContainerComponentParams")) {
            item.magazineAmmo = qs(getOr(c, "ammoParamsRecord"));
            item.magazineCapacity = int(num(c, "maxAmmoCount"));
        }
        break;
    case Kind::Throwable:
        if (const Node blast = findDescendant(root, "explosionParams")) {
            item.blast = damageIn(find(blast, "damage"));
            item.blastRadius = num(blast, "maxRadius");
        }
        break;
    default:
        break;
    }
    if (isArmor(item.kind)) {
        item.armor = armor(root);
        item.storage = storage(root);
    }
    catalog_.items.push_back(std::move(item));
}

}

bool isArmor(Kind kind)
{
    switch (kind) {
    case Kind::Undersuit:
    case Kind::Helmet:
    case Kind::Core:
    case Kind::Arms:
    case Kind::Legs:
    case Kind::Backpack:
        return true;
    default:
        return false;
    }
}

bool isSkin(const Item &item)
{
    static const QRegularExpression quoted(QStringLiteral("[\"\u201C][^\"\u201D]*[\"\u201D]"));
    switch (item.kind) {
    case Kind::Weapon:
    case Kind::Knife:
    case Kind::Gadget:
    case Kind::Throwable:
    case Kind::Consumable:
    case Kind::Deployable:
        return item.name.contains(quoted);
    default:
        return false;
    }
}

Kind kindOf(const QString &type, const QString &subType)
{
    if (type == u"Char_Armor_Undersuit")
        return Kind::Undersuit;
    if (type == u"Char_Armor_Helmet")
        return Kind::Helmet;
    if (type == u"Char_Armor_Torso")
        return Kind::Core;
    if (type == u"Char_Armor_Arms")
        return Kind::Arms;
    if (type == u"Char_Armor_Legs")
        return Kind::Legs;
    if (type == u"Char_Armor_Backpack")
        return Kind::Backpack;
    if (type == u"WeaponPersonal") {
        if (subType == u"Gadget")
            return Kind::Gadget;
        if (subType == u"Knife")
            return Kind::Knife;
        if (subType == u"Grenade")
            return Kind::Throwable;
        return Kind::Weapon;
    }
    if (type == u"WeaponAttachment") {
        if (subType == u"IronSight")
            return Kind::Optic;
        if (subType == u"Barrel")
            return Kind::Barrel;
        if (subType == u"BottomAttachment" || subType == u"Utility")
            return Kind::Underbarrel;
        if (subType == u"Magazine" || subType == u"Rocket" || subType == u"Missile")
            return Kind::Magazine;
        return Kind::Other;
    }
    if (type == u"Light")
        return Kind::Underbarrel;
    if (type == u"FPS_Consumable")
        return Kind::Consumable;
    if (type == u"FPS_Deployable")
        return Kind::Deployable;
    if (type == u"Gadget")
        return Kind::Gadget;
    return Kind::Other;
}

Damage scaled(const Damage &a, const Damage &b)
{
    return {a.physical * b.physical, a.energy * b.energy,           a.distortion * b.distortion,
            a.thermal * b.thermal,   a.biochemical * b.biochemical, a.stun * b.stun};
}

Damage Ammo::at(double metres) const
{
    const auto one = [metres](double base, double start, double perMetre, double floor) {
        if (base <= 0 || perMetre <= 0 || metres <= start)
            return base;
        return std::max(std::min(base, floor), base - perMetre * (metres - start));
    };
    return {one(damage.physical, dropStart.physical, dropPerMetre.physical, dropFloor.physical),
            one(damage.energy, dropStart.energy, dropPerMetre.energy, dropFloor.energy),
            one(damage.distortion, dropStart.distortion, dropPerMetre.distortion, dropFloor.distortion),
            one(damage.thermal, dropStart.thermal, dropPerMetre.thermal, dropFloor.thermal),
            one(damage.biochemical, dropStart.biochemical, dropPerMetre.biochemical, dropFloor.biochemical),
            one(damage.stun, dropStart.stun, dropPerMetre.stun, dropFloor.stun)};
}

Modifier &Modifier::operator*=(const Modifier &o)
{
    damage *= o.damage;
    fireRate *= o.fireRate;
    speed *= o.speed;
    sound *= o.sound;
    spreadMin *= o.spreadMin;
    spreadMax *= o.spreadMax;
    recoil *= o.recoil;
    adsTime *= o.adsTime;
    return *this;
}

QString Item::gradeLetter() const
{
    return grade >= 1 && grade <= 26 ? QString(QChar(u'A' + grade - 1)) : QString();
}

QString Item::armorClass() const
{
    if (!isArmor(kind))
        return QString();
    for (const char *c : {"Light", "Medium", "Heavy"}) {
        const QString cls = QString::fromLatin1(c);
        if (subType.compare(cls, Qt::CaseInsensitive) == 0 ||
            (armor && armor->resistanceName.startsWith(cls, Qt::CaseInsensitive)))
            return cls;
    }
    return QString();
}

const BodyPart *Body::part(const QString &key) const
{
    for (const BodyPart &p : parts)
        if (p.key.compare(key, Qt::CaseInsensitive) == 0)
            return &p;
    return nullptr;
}

double Body::speedFactor(double kilograms) const
{
    if (speed.empty() || kilograms <= 0)
        return 1;
    double x0 = 0, y0 = 1;
    for (const auto &[x1, y1] : speed) {
        if (kilograms <= x1)
            return x1 > x0 ? y0 + (y1 - y0) * (kilograms - x0) / (x1 - x0) : y1;
        x0 = x1;
        y0 = y1;
    }
    return y0;
}

const Item *Catalog::item(const QString &id) const
{
    const auto it = byId.constFind(id.toLower());
    return it == byId.cend() ? nullptr : &items[std::size_t(*it)];
}

const Ammo *Catalog::ammoFor(const QString &guid) const
{
    const auto it = ammo.constFind(guid);
    return it == ammo.cend() ? nullptr : &*it;
}

bool fits(const Port &port, const Item &item)
{
    return loadout::parse::accepts(port, {item.type, item.subType, item.size, item.tags, item.requiredTags},
                                   {});
}

Catalog buildCatalog(const CatalogSources &sources, const std::atomic<bool> *cancel)
{
    static const IniMap empty;
    CatalogSources s = sources;
    if (!s.loc)
        s.loc = &empty;
    const auto store = enh::RecordStore::scan(s.recordsDir);
    Builder builder(s, *store);
    builder.addBody();
    builder.addAmmo();
    builder.addItems(cancel);
    return builder.take();
}

}
