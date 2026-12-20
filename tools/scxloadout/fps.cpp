#include "fps.h"

#include "core/fps/Catalog.h"
#include "core/fps/Kit.h"
#include "core/fps/Performance.h"
#include "core/pipeline/Extraction.h"

#include <QElapsedTimer>
#include <QMap>

#include <cmath>
#include <cstdio>

using namespace core;
using namespace core::fps;

namespace {

QByteArray u8(const QString &s)
{
    return s.toUtf8();
}

const char *kindName(Kind k)
{
    static const char *const names[] = {"undersuit",  "helmet", "core",        "arms",     "legs",
                                        "backpack",   "weapon", "gadget",      "knife",    "throwable",
                                        "optic",      "barrel", "underbarrel", "magazine", "consumable",
                                        "deployable", "other"};
    return names[static_cast<int>(k)];
}

QString damageText(const Damage &d)
{
    QStringList parts;
    const std::pair<const char *, double> types[] = {{"phys", d.physical},   {"energy", d.energy},
                                                     {"dist", d.distortion}, {"therm", d.thermal},
                                                     {"bio", d.biochemical}, {"stun", d.stun}};
    for (const auto &[name, v] : types)
        if (v != 0)
            parts << QStringLiteral("%1 %2").arg(QLatin1StringView(name)).arg(v, 0, 'g', 4);
    return parts.isEmpty() ? QStringLiteral("-") : parts.join(QStringLiteral(", "));
}

Catalog load(const QString &cache, const IniMap &loc)
{
    QElapsedTimer timer;
    timer.start();
    Catalog catalog = buildCatalog({dataForgeRecordsDir(cache), &loc});
    std::fprintf(stderr, "built in %.2fs: %zu items, %lld ammo, armor data: %s\n", timer.elapsed() / 1000.0,
                 catalog.items.size(), static_cast<long long>(catalog.ammo.size()),
                 catalog.hasArmorData ? "yes" : "no");
    return catalog;
}

void printWeapon(const WeaponStats &w, double gravity)
{
    std::printf("  %s: %s  mag %s (%d)  ammo %s  v %.0f m/s  range %.0f m  zoom %.1fx%s  mass %.2f kg\n",
                u8(w.path).constData(), u8(w.weapon->name).constData(),
                w.magazine ? u8(w.magazine->name).constData() : "-", w.capacity,
                w.ammo ? u8(w.ammo->id).constData() : "-", w.velocity, w.range, w.zoom,
                w.gravity ? "" : "  (no drop)", w.mass);
    for (const ModeStats &m : w.modes)
        std::printf("    %-8s %-6s rate %4.0f  cyclic %6.1f  alpha %6.2f  dps %6.1f  [%s]%s\n",
                    u8(m.name).constData(), u8(m.kind).constData(), m.rate, m.cyclic, m.alpha(), m.dps(),
                    u8(damageText(m.perShot)).constData(),
                    m.blast.total() > 0 ? qPrintable(QStringLiteral("  blast ") + damageText(m.blast)) : "");
    if (w.modes.empty() || !w.ammo)
        return;
    std::printf("    %8s %8s %10s %10s\n", "metres", "damage", "drop cm", "flight s");
    for (const double d : {10.0, 25.0, 50.0, 100.0, 200.0, 300.0, 500.0}) {
        if (d > w.range + 1e-6)
            break;
        std::printf("    %8.0f %8.2f %10.1f %10.3f\n", d, w.damageAt(w.modes.front(), d).total(),
                    w.drop(d, gravity) * 100, w.flightTime(d));
    }
}

}

int fpsAudit(const QString &cache, const QString &baseIni)
{
    const IniMap loc = loadIni(baseIni);
    const Catalog catalog = load(cache, loc);
    QMap<QString, QPair<int, int>> kinds;
    for (const Item &i : catalog.items) {
        auto &c = kinds[QLatin1StringView(kindName(i.kind))];
        ++c.first;
        c.second += i.listed;
    }
    std::printf("items by kind (total / listed):\n");
    for (auto it = kinds.cbegin(); it != kinds.cend(); ++it)
        std::printf("  %-12s %5d / %5d\n", u8(it.key()).constData(), it.value().first, it.value().second);

    const Body &b = catalog.body;
    std::printf("\nhealth pool %.0f, %zu body parts, %zu speed steps\n", b.pool, b.parts.size(),
                b.speed.size());
    for (const BodyPart &p : b.parts)
        std::printf("  %-9s hp %4.0f  x%.2f (naked x%.2f)\n", u8(p.key).constData(), p.health, p.multiplier,
                    p.nakedMultiplier);
    for (const double kg : {0.0, 22.0, 42.0, 63.0, 100.0, 250.0})
        std::printf("  speed at %3.0f kg: %.3f\n", kg, b.speedFactor(kg));
    std::printf("resistance presets:");
    for (auto it = b.resistances.cbegin(); it != b.resistances.cend(); ++it)
        std::printf(" %s", u8(it.key()).constData());
    std::printf("\n");

    int noModes = 0, noAmmo = 0, armorNoResist = 0, armorNoParts = 0, noMass = 0;
    QStringList noAmmoIds, unresolvedMags;
    for (const Item &i : catalog.items) {
        if (!i.listed)
            continue;
        noMass += i.mass <= 0;
        if (i.kind == Kind::Weapon && i.weapon) {
            noModes += i.weapon->modes.empty();
            bool fed = !i.weapon->ammo.isEmpty() && catalog.ammoFor(i.weapon->ammo);
            for (const LoadoutEntry &e : i.loadout)
                if (const Item *m = catalog.item(e.item); m && m->kind == Kind::Magazine)
                    fed = fed || catalog.ammoFor(m->magazineAmmo);
            if (!fed) {
                ++noAmmo;
                noAmmoIds << i.id;
            }
        }
        if (i.kind == Kind::Magazine && !catalog.ammoFor(i.magazineAmmo))
            unresolvedMags << i.id;
        if (i.armor && i.kind != Kind::Backpack) {
            armorNoResist += i.armor->resistanceName.isEmpty();
            armorNoParts += i.armor->protects.isEmpty();
        }
    }
    std::printf("\nlisted weapons without fire modes: %d\n", noModes);
    std::printf("listed weapons whose stock magazine has no known ammo: %d %s\n", noAmmo,
                u8(noAmmoIds.mid(0, 12).join(u' ')).constData());
    std::printf("listed magazines with unknown ammo: %lld %s\n",
                static_cast<long long>(unresolvedMags.size()),
                u8(unresolvedMags.mid(0, 12).join(u' ')).constData());
    std::printf("listed armor without a resistance: %d, without protected parts: %d\n", armorNoResist,
                armorNoParts);
    std::printf("listed items without mass: %d\n", noMass);
    QMap<QString, QStringList> hidden;
    for (const Item &i : catalog.items)
        if (!i.listed)
            hidden[QLatin1StringView(kindName(i.kind))]
                << i.id + (i.named ? QStringLiteral("(\"") + i.name + u'"' + u')' : QString());
    std::printf("\nunlisted samples:\n");
    for (auto it = hidden.cbegin(); it != hidden.cend(); ++it)
        std::printf("  %-12s %s\n", u8(it.key()).constData(),
                    u8(it.value().mid(0, 6).join(u' ')).constData());
    return 0;
}

int fpsKit(const QString &cache, const QString &baseIni, const QStringList &ids)
{
    const IniMap loc = loadIni(baseIni);
    const Catalog catalog = load(cache, loc);
    Kit kit(catalog);
    for (const QString &id : ids) {
        const Item *item = catalog.item(id);
        if (!item) {
            std::printf("unknown item %s\n", u8(id).constData());
            continue;
        }
        bool placed = false;
        for (const Slot &s : kit.layout())
            if (!s.item && s.parent.isEmpty() && fits(s.port, *item) && kit.setItem(s.path, id)) {
                placed = true;
                break;
            }
        if (!placed)
            std::printf("no free slot for %s (%s)\n", u8(id).constData(), kindName(item->kind));
    }
    std::printf("filled %d magazine pouches\n", kit.fillMagazines());

    std::printf("\nlayout:\n");
    for (const Slot &s : kit.layout())
        std::printf("  %-36s %-10s S%d-%d  %s\n", u8(s.path).constData(), u8(s.provider).constData(),
                    s.port.minSize, s.port.maxSize, s.item ? u8(s.item->name).constData() : "-");

    const KitTotals t = totals(kit);
    std::printf("\nmass %.2f kg (armor %.2f, weapons %.2f, ammo %.2f, gear %.2f) -> speed %.3f\n", t.mass,
                t.armorMass, t.weaponMass, t.ammoMass, t.gearMass, catalog.body.speedFactor(t.mass));
    std::printf("storage %.0f uSCU, magazines %d, throwables %d, consumables %d\n", t.storage, t.magazines,
                t.throwables, t.consumables);
    if (t.hasTemperature)
        std::printf("temperature %.0f to %.0f C%s\n", t.tempMin, t.tempMax,
                    t.exposed.isEmpty() ? ""
                                        : qPrintable(QStringLiteral(", exposed: ") + t.exposed.join(u' ')));
    std::printf("radiation %.0f (dissipates %.1f/s)\n", t.radiation, t.radiationDissipation);
    std::printf("protection:\n");
    for (const PartProtection &p : protection(kit))
        std::printf("  %-9s armor phys x%.3f  body x%.2f%s\n", u8(p.key).constData(), p.armor.physical,
                    p.bodyMultiplier, p.covered ? "" : "  (uncovered)");

    std::printf("\nweapons:\n");
    const std::vector<WeaponStats> ws = weapons(kit);
    for (const WeaponStats &w : ws)
        printWeapon(w, kStandardGravity);
    for (const WeaponStats &w : ws) {
        if (w.modes.empty())
            continue;
        const ModeStats &m = w.modes.front();
        for (const char *preset : {"none", "light", "medium", "heavy"}) {
            const std::vector<PartProtection> target =
                presetProtection(catalog.body, QLatin1StringView(preset));
            QStringList line;
            for (const PartProtection &p : target) {
                if (p.key != u"Head" && p.key != u"Torso" && p.key != u"LeftLeg")
                    continue;
                const Kill k = toDown(m, w.damageAt(m, 25), p, catalog.body.pool, w.capacity);
                line << QStringLiteral("%1 %2 shots %3s%4")
                            .arg(p.key)
                            .arg(k.shots)
                            .arg(k.seconds, 0, 'f', 2)
                            .arg(k.reload ? QStringLiteral(" (reload)") : QString());
            }
            std::printf("  %s vs %-6s @25m: %s\n", u8(w.weapon->name).constData(), preset,
                        u8(line.join(QStringLiteral(", "))).constData());
        }
    }
    return 0;
}
