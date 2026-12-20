#include "core/fps/Performance.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace core::fps {

namespace {

constexpr double kInfinity = std::numeric_limits<double>::infinity();

const Damage kNoResistance{1, 1, 1, 1, 1, 1};

bool same(const QString &a, const QString &b)
{
    return a.compare(b, Qt::CaseInsensitive) == 0;
}

}

double ModeStats::timeFor(int shots) const
{
    if (shots <= 0)
        return 0;
    const double interval = rate > 0 ? 60.0 / rate : 0;
    if (kind == u"Charge") {
        const int perCharge = std::max(1, burst);
        const int charges = (shots + perCharge - 1) / perCharge;
        return chargeTime * charges + chargeCooldown * (charges - 1) + (shots - charges) * interval;
    }
    if (kind == u"Burst") {
        const int perBurst = std::max(1, burst);
        return (shots - 1) * interval + ((shots - 1) / perBurst) * burstCooldown;
    }
    return (shots - 1) * interval;
}

double ModeStats::beamFactor(double metres) const
{
    if (metres <= beamFull)
        return 1;
    if (metres >= beamZero || beamZero <= beamFull)
        return 0;
    return (beamZero - metres) / (beamZero - beamFull);
}

Damage WeaponStats::damageAt(const ModeStats &mode, double metres) const
{
    if (mode.beam)
        return mode.perShot * mode.beamFactor(metres);
    if (!ammo)
        return {};
    Damage d = ammo->at(metres) * mode.damageFactor;
    d += mode.blast;
    return d;
}

double WeaponStats::flightTime(double metres) const
{
    if (velocity <= 0 || metres < 0)
        return kInfinity;
    double t = metres / velocity;
    if (drag > 0) {
        if (drag * metres >= velocity)
            return kInfinity;
        t = -std::log1p(-drag * metres / velocity) / drag;
    }
    if (ammo && ammo->lifetime > 0 && t > ammo->lifetime + 1e-9)
        return kInfinity;
    return t;
}

double WeaponStats::drop(double metres, double g) const
{
    const double t = flightTime(metres);
    if (!std::isfinite(t))
        return kInfinity;
    if (!gravity || g <= 0)
        return 0;
    if (drag > 0)
        return g / drag * (t - (1 - std::exp(-drag * t)) / drag);
    return 0.5 * g * t * t;
}

double WeaponStats::holdOver(double metres, double zero, double g) const
{
    const double fall = drop(metres, g);
    if (zero <= 0 || !std::isfinite(fall))
        return fall;
    const double atZero = drop(zero, g);
    return std::isfinite(atZero) ? fall - atZero * metres / zero : fall;
}

WeaponStats weaponStats(const Catalog &catalog, const Item &weapon, const Item *magazine,
                        const Modifier &mods, const Item *optic)
{
    const Item *w = &weapon;
    WeaponStats s;
    s.weapon = w;
    s.mass = w->mass;
    s.magazine = magazine;
    s.mods = mods;
    if (!w->weapon)
        return s;
    if (s.magazine) {
        s.ammo = catalog.ammoFor(s.magazine->magazineAmmo);
        s.capacity = s.magazine->magazineCapacity;
    }
    if (!s.ammo && !w->weapon->ammo.isEmpty()) {
        s.ammo = catalog.ammoFor(w->weapon->ammo);
        s.capacity = w->weapon->capacity;
    }
    s.zoom = w->weapon->zoom;
    s.adsTime = w->weapon->adsTime * s.mods.adsTime;
    if (optic && optic->modifier) {
        const Modifier &o = *optic->modifier;
        if (o.zoom > 0)
            s.zoom = o.zoom;
        if (o.secondZoom > 1 && o.secondZoom != s.zoom)
            s.secondZoom = o.secondZoom;
        s.zeroMax = o.zeroMax;
        s.zeroStep = o.zeroStep;
    }
    if (s.ammo) {
        s.velocity = s.ammo->speed * s.mods.speed;
        s.range = s.velocity * s.ammo->lifetime;
        s.drag = s.ammo->drag;
        s.gravity = s.ammo->gravity;
    }
    for (const FireMode &fm : w->weapon->modes) {
        ModeStats m;
        m.name = fm.name;
        m.kind = fm.kind;
        m.rate = fm.fireRate * s.mods.fireRate;
        m.pellets = fm.pellets;
        m.ammoCost = fm.ammoCost;
        m.spreadMin = fm.spreadMin * s.mods.spreadMin;
        m.spreadMax = fm.spreadMax * s.mods.spreadMax;
        m.burst = fm.burst;
        m.burstCooldown = fm.burstCooldown;
        m.chargeTime = fm.chargeTime;
        m.chargeCooldown = fm.chargeCooldown;
        m.damageFactor =
            fm.pellets * fm.damageMultiplier * s.mods.damage * (fm.kind == u"Charge" ? fm.chargeDamage : 1.0);
        if (fm.kind == u"Beam") {
            m.beam = true;
            m.perShot = fm.beamDps * s.mods.damage;
            m.beamFull = fm.beamFull;
            m.beamZero = fm.beamZero;
            m.beamDraw = fm.beamDraw;
            s.modes.push_back(std::move(m));
            continue;
        }
        if (s.ammo) {
            m.perShot = s.ammo->damage * m.damageFactor;
            m.blast = s.ammo->explosion * m.damageFactor;
        }
        const double interval = m.rate > 0 ? 60.0 / m.rate : 0;
        if (m.rate <= 0) {
            m.cyclic = 0;
        } else if (m.kind == u"Burst") {
            const int perBurst = std::max(1, m.burst);
            m.cyclic = 60.0 * perBurst / (perBurst * interval + m.burstCooldown);
        } else if (m.kind == u"Charge") {
            const int perCharge = std::max(1, m.burst);
            const double period = m.chargeTime + m.chargeCooldown + (perCharge - 1) * interval;
            m.cyclic = period > 0 ? 60.0 * perCharge / period : m.rate;
        } else {
            m.cyclic = m.rate;
        }
        s.modes.push_back(std::move(m));
    }
    // A beam weapon's battery is not a projectile: its reach is the beam's.
    if (!s.modes.empty() &&
        std::all_of(s.modes.begin(), s.modes.end(), [](const ModeStats &m) { return m.beam; })) {
        s.velocity = 0;
        s.gravity = false;
        s.range = 0;
        for (const ModeStats &m : s.modes)
            s.range = std::max(s.range, m.beamZero);
    }
    return s;
}

std::optional<WeaponStats> weaponAt(const Kit &kit, const QString &mount)
{
    const Item *w = kit.item(mount);
    if (!w || w->kind != Kind::Weapon || !w->weapon || !kit.catalog())
        return std::nullopt;
    double mass = w->mass;
    const Item *magazine = nullptr, *optic = nullptr;
    Modifier mods;
    for (const Slot &slot : kit.layout()) {
        if (!same(slot.parent, mount) || !slot.item)
            continue;
        const Item *a = slot.item;
        mass += a->mass;
        if (a->kind == Kind::Magazine)
            magazine = a;
        if (a->modifier) {
            mods *= *a->modifier;
            if (a->kind == Kind::Optic)
                optic = a;
        }
    }
    WeaponStats s = weaponStats(*kit.catalog(), *w, magazine, mods, optic);
    s.path = mount;
    s.mass = mass;
    return s;
}

std::vector<WeaponStats> weapons(const Kit &kit)
{
    std::vector<WeaponStats> out;
    for (const Slot &s : kit.layout())
        if (!s.armor && s.parent.isEmpty())
            if (auto w = weaponAt(kit, s.path))
                out.push_back(std::move(*w));
    return out;
}

double healthDamage(const Damage &d)
{
    return d.physical + d.energy + d.thermal + d.biochemical;
}

std::vector<PartProtection> protection(const Kit &kit)
{
    std::vector<PartProtection> out;
    if (!kit.catalog())
        return out;
    std::vector<const ArmorData *> pieces;
    for (const Slot &s : kit.layout())
        if (s.armor && s.item && s.item->armor)
            pieces.push_back(&*s.item->armor);
    for (const BodyPart &part : kit.catalog()->body.parts) {
        PartProtection p;
        p.key = part.key;
        for (const ArmorData *a : pieces)
            if (a->protects.contains(part.key, Qt::CaseInsensitive)) {
                p.armor = scaled(p.armor, a->resistance);
                p.covered = true;
            }
        p.bodyMultiplier = p.covered ? part.multiplier : part.nakedMultiplier;
        out.push_back(p);
    }
    return out;
}

std::vector<PartProtection> presetProtection(const Body &body, const QString &preset)
{
    std::vector<PartProtection> out;
    const bool suit = !same(preset, QStringLiteral("none"));
    const bool armored = suit && !same(preset, QStringLiteral("undersuit"));
    const Damage undersuit = body.resistances.value(QStringLiteral("undersuitarmor"), kNoResistance);
    const Damage armor = body.resistances.value(preset.toLower() + QStringLiteral("armor"), kNoResistance);
    for (const BodyPart &part : body.parts) {
        PartProtection p;
        p.key = part.key;
        const bool head = same(part.key, QStringLiteral("Head"));
        if (suit && !head) {
            p.armor = scaled(p.armor, undersuit);
            p.covered = true;
        }
        if (armored) {
            p.armor = scaled(p.armor, armor);
            p.covered = true;
        }
        p.bodyMultiplier = p.covered ? part.multiplier : part.nakedMultiplier;
        out.push_back(p);
    }
    return out;
}

Kill toDown(const ModeStats &mode, const Damage &hit, const PartProtection &part, double pool, int capacity)
{
    Kill k;
    const double per = part.taken(hit);
    if (per <= 1e-9 || pool <= 0)
        return k;
    if (mode.beam) {
        k.possible = true;
        k.seconds = pool / per;
        k.reload = capacity > 0 && mode.beamDraw > 0 && k.seconds > capacity / mode.beamDraw;
        return k;
    }
    k.shots = int(std::ceil(pool / per - 1e-9));
    k.possible = true;
    k.seconds = mode.timeFor(k.shots);
    k.reload = capacity > 0 && k.shots * mode.ammoCost > capacity;
    return k;
}

KitTotals totals(const Kit &kit)
{
    KitTotals t;
    struct Piece
    {
        const ArmorData *armor;
        int depth;
    };
    std::vector<Piece> pieces;
    for (const Slot &s : kit.layout()) {
        const Item *item = s.item;
        if (!item)
            continue;
        t.mass += item->mass;
        if (s.armor) {
            t.armorMass += item->mass;
            t.storage += item->storage;
            if (item->armor) {
                t.radiation += item->armor->radiation;
                t.radiationDissipation += item->armor->radiationDissipation;
                if (item->armor->hasTemperature && !item->armor->protects.isEmpty())
                    pieces.push_back({&*item->armor, same(s.path, QStringLiteral("undersuit")) ? 1 : 2});
            }
        } else if (item->kind == Kind::Magazine) {
            t.ammoMass += item->mass;
            if (s.parent.isEmpty())
                ++t.magazines;
        } else if (item->kind == Kind::Weapon || item->kind == Kind::Knife || !s.parent.isEmpty()) {
            t.weaponMass += item->mass;
        } else {
            t.gearMass += item->mass;
            t.throwables += item->kind == Kind::Throwable;
            t.consumables += item->kind == Kind::Consumable;
        }
    }

    // Each body part takes the rating of the outermost piece covering it; the
    // kit is rated for what every covered part can stand.
    QStringList parts;
    if (kit.catalog())
        for (const BodyPart &p : kit.catalog()->body.parts)
            parts << p.key;
    if (parts.isEmpty())
        for (const Piece &p : pieces)
            for (const QString &k : p.armor->protects)
                if (!parts.contains(k, Qt::CaseInsensitive))
                    parts << k;
    for (const QString &part : std::as_const(parts)) {
        const Piece *best = nullptr;
        for (const Piece &p : pieces)
            if (p.armor->protects.contains(part, Qt::CaseInsensitive) && (!best || p.depth > best->depth))
                best = &p;
        if (!best) {
            t.exposed << part;
            continue;
        }
        if (!t.hasTemperature) {
            t.tempMin = best->armor->tempMin;
            t.tempMax = best->armor->tempMax;
            t.hasTemperature = true;
        } else {
            t.tempMin = std::max(t.tempMin, best->armor->tempMin);
            t.tempMax = std::min(t.tempMax, best->armor->tempMax);
        }
    }
    return t;
}

}
