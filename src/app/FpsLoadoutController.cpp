#include "FpsLoadoutController.h"

#include "AppController.h"
#include "PickerTable.h"
#include "core/fps/Performance.h"
#include "core/i18n/Translator.h"
#include "core/pipeline/Extraction.h"
#include "core/text/IniFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QLoggingCategory>
#include <QSaveFile>
#include <QSet>

#include <algorithm>
#include <cmath>

Q_DECLARE_LOGGING_CATEGORY(lcApp)

using namespace core;
using namespace core::fps;

namespace {

QString text(const char *key, const QVariantHash &args = {})
{
    return core::i18n::tr(key, args);
}

QString num(double v, int decimals = 0)
{
    if (!std::isfinite(v))
        return QStringLiteral("–");
    QString s = QLocale().toString(v, 'f', decimals);
    if (decimals > 0) {
        const QChar point = QLocale().decimalPoint().front();
        while (s.endsWith(u'0'))
            s.chop(1);
        if (s.endsWith(point))
            s.chop(1);
    }
    return s;
}

QString kg(double v)
{
    return num(v, 1) + QStringLiteral(" kg");
}

QString metres(double m)
{
    if (!std::isfinite(m))
        return QStringLiteral("–");
    return m >= 10'000 ? num(m / 1000, 1) + QStringLiteral(" km") : num(m) + QStringLiteral(" m");
}

QString seconds(double s)
{
    if (!std::isfinite(s))
        return QStringLiteral("–");
    return num(s, s < 10 ? 2 : 1) + QStringLiteral(" s");
}

QString percent(double fraction)
{
    return num(fraction * 100) + u'%';
}

// A multiplier as a change: 0.7 is "−30%", 1.2 is "+20%".
QString change(double multiplier)
{
    const double p = (multiplier - 1) * 100;
    if (std::abs(p) < 0.05)
        return QStringLiteral("0%");
    return (p > 0 ? QStringLiteral("+") : QStringLiteral("\u2212")) +
           num(std::abs(p), std::abs(p) < 10 ? 1 : 0) + u'%';
}

QString microScu(double v)
{
    return v >= 1000 ? num(v / 1000, 1) + QStringLiteral("K µSCU") : num(v) + QStringLiteral(" µSCU");
}

// A distance the round lands above (+) or below (−) the point of aim.
QString offset(double belowAim)
{
    if (!std::isfinite(belowAim))
        return QStringLiteral("–");
    const double up = -belowAim;
    const QString sign = up > 0.0005    ? QStringLiteral("+")
                         : up < -0.0005 ? QStringLiteral("\u2212")
                                        : QString();
    const double a = std::abs(up);
    return sign +
           (a < 1 ? num(a * 100, a < 0.1 ? 1 : 0) + QStringLiteral(" cm") : num(a, 2) + QStringLiteral(" m"));
}

QString temperature(double min, double max)
{
    return text("fps.temperature_value",
                {{QStringLiteral("min"), num(min)}, {QStringLiteral("max"), num(max)}});
}

QString damageTypes(const Damage &d)
{
    QStringList parts;
    const std::pair<const char *, double> types[] = {
        {"loadout.type_physical", d.physical},     {"loadout.type_energy", d.energy},
        {"loadout.type_distortion", d.distortion}, {"fps.type_thermal", d.thermal},
        {"fps.type_biochemical", d.biochemical},   {"fps.type_stun", d.stun}};
    for (const auto &[key, v] : types)
        if (v > 0)
            parts << num(v, v < 10 ? 2 : 1) + u' ' + text(key).toLower();
    return parts.join(QStringLiteral(" · "));
}

Damage plus(Damage a, const Damage &b)
{
    a += b;
    return a;
}

QVariantMap statRow(const char *labelKey, const QString &value, const QVariant &sort = {})
{
    return statCell(labelKey, text(labelKey), value, sort);
}

// A multiplier's change as a signed percentage, the number change() shows.
double percentChange(double multiplier)
{
    return (multiplier - 1) * 100;
}

QString sizeText(const Port &p)
{
    if (p.maxSize <= 0)
        return QString();
    return p.minSize == p.maxSize || p.minSize <= 0 ? QStringLiteral("S%1").arg(p.maxSize)
                                                    : QStringLiteral("S%1–%2").arg(p.minSize).arg(p.maxSize);
}

QString prettyPortName(QString name)
{
    QStringList words = name.replace(u'_', u' ').split(u' ', Qt::SkipEmptyParts);
    for (QString &w : words)
        w[0] = w[0].toUpper();
    return words.join(u' ');
}

// One representative body part per group, as the protection and kill rows show.
struct PartGroup
{
    const char *labelKey;
    const char *key;
};
constexpr PartGroup kPartGroups[] = {{"fps.part_head", "Head"},
                                     {"fps.part_torso", "Torso"},
                                     {"fps.part_arms", "LeftArm"},
                                     {"fps.part_legs", "LeftLeg"}};

QString partLabel(const QString &key)
{
    if (key.contains(u"Arm", Qt::CaseInsensitive))
        return text("fps.part_arms");
    if (key.contains(u"Leg", Qt::CaseInsensitive))
        return text("fps.part_legs");
    if (key.compare(u"Head", Qt::CaseInsensitive) == 0)
        return text("fps.part_head");
    if (key.compare(u"Torso", Qt::CaseInsensitive) == 0)
        return text("fps.part_torso");
    return key;
}

const PartProtection *findPart(const std::vector<PartProtection> &parts, const char *key)
{
    for (const PartProtection &p : parts)
        if (p.key.compare(QLatin1StringView(key), Qt::CaseInsensitive) == 0)
            return &p;
    return nullptr;
}

// The magazine a weapon ships with, when it has one whose ammo is known.
const Item *stockMagazine(const Catalog &catalog, const Item &weapon)
{
    for (const LoadoutEntry &e : weapon.loadout)
        if (const Item *mag = catalog.item(e.item.isEmpty() ? e.refItem : e.item);
            mag && mag->kind == Kind::Magazine && catalog.ammoFor(mag->magazineAmmo))
            return mag;
    return nullptr;
}

QVariantList weaponRows(const WeaponStats &w)
{
    QVariantList out;
    if (w.modes.empty())
        return out;
    const ModeStats &m = w.modes.front();
    if (m.beam) {
        out << statRow("fps.stat_dps", num(m.dps()), m.dps())
            << statRow("fps.stat_beam_range", metres(m.beamFull) + QStringLiteral(" / ") + metres(m.beamZero),
                       m.beamZero);
    } else {
        out << statRow("fps.stat_alpha", num(m.alpha(), 1), m.alpha())
            << statRow("fps.stat_rate", num(m.cyclic) + QStringLiteral(" rpm"), m.cyclic)
            << statRow("fps.stat_dps", num(m.dps()), m.dps());
        if (w.velocity > 0)
            out << statRow("fps.stat_velocity", num(w.velocity) + QStringLiteral(" m/s"), w.velocity);
    }
    if (w.capacity > 0)
        out << statRow("fps.stat_rounds", num(w.capacity), w.capacity);
    return out;
}

}

FpsLoadoutController::FpsLoadoutController(QObject *parent) : QObject(parent)
{
    connect(&app(), &AppController::pathsChanged, this, [this] {
        loadState();
        emit savedChanged();
        sourcesChanged();
    });
    connect(&app(), &AppController::languageChanged, this, &FpsLoadoutController::sourcesChanged);
    connect(&app(), &AppController::channelChanged, this, &FpsLoadoutController::sourcesChanged);
    loadState();
}

AppController &FpsLoadoutController::app() const
{
    return *AppController::instance();
}

void FpsLoadoutController::setActive(bool active)
{
    if (active_ == active)
        return;
    active_ = active;
    emit activeChanged();
    sourcesChanged();
}

QString FpsLoadoutController::sourceKey() const
{
    const QString cache = app().dataForgeDir();
    const QString baseIni = QFileInfo::exists(app().baseIniPath())
                                ? app().baseIniPath()
                                : app().paths().baseIni(core::kDefaultLanguage);
    QStringList parts{cache, baseIni};
    for (const QString &file : {QDir(cache).filePath(kP4kStampName), baseIni}) {
        const QFileInfo info(file);
        parts << QString::number(info.size()) << QString::number(info.lastModified().toMSecsSinceEpoch());
    }
    return parts.join(u'|');
}

void FpsLoadoutController::sourcesChanged()
{
    if (active_ && !building_ && sourceKey() != builtKey_)
        build();
}

void FpsLoadoutController::reload()
{
    builtKey_.clear();
    if (!building_)
        build();
}

void FpsLoadoutController::extractGameData()
{
    app().extractDataForge(false);
}

void FpsLoadoutController::setStatus(const QString &status)
{
    if (status_ == status)
        return;
    status_ = status;
    emit statusChanged();
}

QList<QPair<QString, QString>> FpsLoadoutController::currentEntries() const
{
    return catalog_ ? kit_.entries() : pending_;
}

void FpsLoadoutController::build()
{
    const QString records = dataForgeRecordsDir(app().dataForgeDir());
    builtKey_ = sourceKey();
    if (!dataForgeRecordsExist(app().dataForgeDir())) {
        pending_ = currentEntries();
        kit_ = Kit();
        catalog_.reset();
        emit catalogChanged();
        refresh();
        setStatus(QStringLiteral("nodata"));
        return;
    }
    building_ = true;
    setStatus(QStringLiteral("loading"));
    const QString baseIni = QFileInfo::exists(app().baseIniPath())
                                ? app().baseIniPath()
                                : app().paths().baseIni(core::kDefaultLanguage);
    app().tasks()->run<std::shared_ptr<const Catalog>>(
        text("fps.loading"), true,
        [records, baseIni](TaskRunner::Job &job) -> std::shared_ptr<const Catalog> {
            job.report(text("fps.loading"));
            const IniMap loc = loadIni(baseIni);
            auto catalog = std::make_shared<const Catalog>(buildCatalog({records, &loc}, job.cancelFlag()));
            return job.cancelled() ? nullptr : catalog;
        },
        [this](std::shared_ptr<const Catalog> catalog) {
            building_ = false;
            if (!catalog) {
                builtKey_.clear();
                setStatus(catalog_ ? QStringLiteral("ready") : QStringLiteral("idle"));
                return;
            }
            const QList<QPair<QString, QString>> entries = currentEntries();
            catalog_ = std::move(catalog);
            kit_ = Kit(*catalog_);
            if (const int skipped = kit_.apply(entries); skipped > 0)
                qCInfo(lcApp) << "fps kit:" << skipped << "items no longer fit and were left out";
            pending_.clear();
            qCInfo(lcApp) << "fps loadout:" << catalog_->items.size() << "items," << catalog_->ammo.size()
                          << "ammo, armor data:" << catalog_->hasArmorData;
            emit catalogChanged();
            refresh();
            setStatus(QStringLiteral("ready"));
            sourcesChanged();
        });
}

void FpsLoadoutController::setCargo(double kilograms)
{
    kilograms = std::max(0.0, kilograms);
    if (qFuzzyCompare(cargo_ + 1, kilograms + 1))
        return;
    cargo_ = kilograms;
    changed();
}

void FpsLoadoutController::setItem(const QString &path, const QString &itemId)
{
    if (kit_.setItem(path, itemId))
        changed();
}

void FpsLoadoutController::clearKit()
{
    kit_.clear();
    changed();
}

int FpsLoadoutController::fillMagazines()
{
    const int filled = kit_.fillMagazines();
    if (filled > 0)
        changed();
    return filled;
}

void FpsLoadoutController::changed()
{
    refresh();
    writeState();
}

QString FpsLoadoutController::slotLabel(const Slot &slot) const
{
    if (slot.armor) {
        const QByteArray key = "fps.slot_" + slot.path.toLatin1();
        return text(key.constData());
    }
    if (!slot.parent.isEmpty()) {
        const QString name = slot.port.name.toLower();
        for (const char *kind : {"optics", "barrel", "underbarrel", "magazine"})
            if (name.startsWith(QLatin1StringView(kind))) {
                const QByteArray key = QByteArray("fps.attach_") + kind;
                return text(key.constData());
            }
    }
    return slot.port.label.isEmpty() ? prettyPortName(slot.port.name) : slot.port.label;
}

QVariantList FpsLoadoutController::statsOf(const Item &item) const
{
    QVariantList out;
    const auto add = [&](const char *key, const QString &value, const QVariant &sort) {
        if (!value.isEmpty())
            out << statRow(key, value, sort);
    };
    if (item.armor && isArmor(item.kind)) {
        const ArmorData &a = *item.armor;
        if (!a.protects.isEmpty())
            add("fps.stat_damage_taken", change(a.resistance.physical), percentChange(a.resistance.physical));
        if (a.hasTemperature) {
            add("fps.stat_temp_min", num(a.tempMin) + QStringLiteral(" °C"), a.tempMin);
            add("fps.stat_temp_max", num(a.tempMax) + QStringLiteral(" °C"), a.tempMax);
        }
    }
    if (item.storage > 0)
        add("fps.stat_storage", microScu(item.storage), item.storage);
    if (item.weapon && catalog_ && !item.weapon->modes.empty()) {
        // As it ships, so it reads the same as the weapon's card once fitted.
        const WeaponStats w = weaponStats(*catalog_, item, stockMagazine(*catalog_, item));
        if (w.ammo || w.modes.front().beam)
            out << weaponRows(w);
    }
    if (item.kind == Kind::Magazine && catalog_) {
        add("fps.stat_rounds", num(item.magazineCapacity), item.magazineCapacity);
        if (const Ammo *a = catalog_->ammoFor(item.magazineAmmo)) {
            const Damage hit = plus(a->damage, a->explosion);
            add("fps.stat_per_round", damageTypes(hit), hit.total());
        }
    }
    if (const auto &m = item.modifier) {
        if (item.kind == Kind::Optic && m->zoom > 0)
            add("fps.stat_zoom",
                num(m->zoom, 1) + u'×' +
                    (m->secondZoom > 1 && m->secondZoom != m->zoom
                         ? QStringLiteral(" / ") + num(m->secondZoom, 1) + u'×'
                         : QString()),
                m->zoom);
        if (m->zeroMax > 0)
            add("fps.stat_zeroing", metres(m->zeroMax), m->zeroMax);
        const std::pair<const char *, double> changes[] = {
            {"fps.stat_damage", m->damage},  {"fps.stat_fire_rate", m->fireRate},
            {"fps.stat_velocity", m->speed}, {"fps.stat_spread", m->spreadMax},
            {"fps.stat_recoil", m->recoil},  {"fps.stat_noise", m->sound}};
        for (const auto &[key, value] : changes)
            if (std::abs(value - 1) > 1e-6)
                add(key, change(value), percentChange(value));
    }
    if (item.kind == Kind::Throwable && item.blast.total() > 0) {
        add("fps.stat_blast", damageTypes(item.blast), item.blast.total());
        add("fps.stat_radius", metres(item.blastRadius), item.blastRadius);
    }
    if (item.mass > 0)
        add("fps.stat_mass", kg(item.mass), item.mass);
    return out;
}

QVariantMap FpsLoadoutController::itemMap(const Item &item) const
{
    QString cls = item.armorClass();
    if (cls.isEmpty())
        cls = item.itemClass;
    return {{QStringLiteral("id"), item.id},
            {QStringLiteral("name"), item.name},
            {QStringLiteral("maker"),
             item.manufacturerCode.isEmpty() ? item.manufacturer : item.manufacturerCode},
            {QStringLiteral("size"),
             item.size > 0 && !isArmor(item.kind) ? QStringLiteral("S%1").arg(item.size) : QString()},
            {QStringLiteral("grade"), isArmor(item.kind) ? QString() : item.gradeLetter()},
            {QStringLiteral("cls"), cls},
            {QStringLiteral("stats"), statsOf(item)}};
}

void FpsLoadoutController::refresh()
{
    sections_.clear();
    summary_.clear();
    weapons_.clear();
    if (!catalog_) {
        emit kitChanged();
        return;
    }
    const std::vector<Slot> layout = kit_.layout();

    QHash<QString, QVariantList> rowsByGroup;
    QVariantList weaponCards;
    for (const Slot &s : layout) {
        const QString group = groupOf(s);
        QVariantMap item;
        if (s.item) {
            item = itemMap(*s.item);
            if (s.item->kind == Kind::Weapon)
                if (const auto w = weaponAt(kit_, s.path))
                    item.insert(QStringLiteral("stats"),
                                weaponRows(*w) +
                                    QVariantList{statRow("fps.stat_mass", kg(w->mass), w->mass)});
        }
        const QVariantMap row{{QStringLiteral("path"), s.path},
                              {QStringLiteral("label"), slotLabel(s)},
                              {QStringLiteral("size"), s.armor ? QString() : sizeText(s.port)},
                              {QStringLiteral("editable"), true},
                              {QStringLiteral("depth"), s.parent.isEmpty() ? 0 : 1},
                              {QStringLiteral("item"), s.item ? QVariant(item) : QVariant()}};
        if (group == u"weapons") {
            if (s.parent.isEmpty()) {
                weaponCards << QVariantMap{{QStringLiteral("path"), s.path},
                                           {QStringLiteral("rows"), QVariantList{row}}};
                if (s.item && s.item->kind == Kind::Weapon)
                    weapons_ << QVariantMap{{QStringLiteral("path"), s.path},
                                            {QStringLiteral("label"), slotLabel(s)},
                                            {QStringLiteral("name"), s.item->name}};
            } else if (!weaponCards.isEmpty()) {
                QVariantMap card = weaponCards.takeLast().toMap();
                QVariantList rows = card.value(QStringLiteral("rows")).toList();
                rows << row;
                card.insert(QStringLiteral("rows"), rows);
                weaponCards << card;
            }
            continue;
        }
        rowsByGroup[group] << row;
    }
    for (const char *key : {"armor", "weapons", "ammo", "throwables", "utility", "medical"}) {
        const QString k = QLatin1StringView(key);
        QVariantList cards;
        if (k == u"weapons")
            cards = weaponCards;
        else if (rowsByGroup.contains(k))
            cards << QVariantMap{{QStringLiteral("path"), k}, {QStringLiteral("rows"), rowsByGroup.value(k)}};
        if (cards.isEmpty())
            continue;
        const QByteArray titleKey = "fps.section_" + QByteArray(key);
        sections_ << QVariantMap{{QStringLiteral("key"), k},
                                 {QStringLiteral("title"), text(titleKey.constData())},
                                 {QStringLiteral("cards"), cards}};
    }

    const Body &body = catalog_->body;
    const KitTotals t = totals(kit_);
    const double carried = t.mass + cargo_;
    QVariantList breakdown;
    const std::pair<const char *, double> parts[] = {{"fps.mass_armor", t.armorMass},
                                                     {"fps.mass_weapons", t.weaponMass},
                                                     {"fps.mass_ammo", t.ammoMass},
                                                     {"fps.mass_gear", t.gearMass},
                                                     {"fps.mass_cargo", cargo_}};
    for (const auto &[key, value] : parts)
        if (value > 0)
            breakdown << statRow(key, kg(value));

    QVariantList protectionRows;
    const std::vector<PartProtection> mine = protection(kit_);
    for (const PartGroup &g : kPartGroups) {
        const PartProtection *p = findPart(mine, g.key);
        if (!p)
            continue;
        const double taken = p->bodyMultiplier * p->armor.physical;
        protectionRows << QVariantMap{
            {QStringLiteral("label"), text(g.labelKey)},
            {QStringLiteral("armor"), p->covered ? change(p->armor.physical) : text("fps.uncovered")},
            {QStringLiteral("multiplier"), u'×' + num(p->bodyMultiplier, 2)},
            {QStringLiteral("ehp"), taken > 0 ? num(body.pool / taken) : QStringLiteral("–")},
            {QStringLiteral("covered"), p->covered}};
    }
    QStringList exposed;
    for (const QString &k : t.exposed)
        if (const QString l = partLabel(k); !exposed.contains(l))
            exposed << l;
    const Item *core = kit_.item(QStringLiteral("core"));
    summary_ = {
        {QStringLiteral("mass"), kg(t.mass)},
        {QStringLiteral("carried"), kg(carried)},
        {QStringLiteral("speed"), body.speed.empty() ? QString() : percent(body.speedFactor(carried))},
        {QStringLiteral("breakdown"), breakdown},
        {QStringLiteral("storage"), t.storage > 0 ? microScu(t.storage) : QStringLiteral("–")},
        {QStringLiteral("carry"), text("fps.carry_value", {{QStringLiteral("magazines"), t.magazines},
                                                           {QStringLiteral("throwables"), t.throwables},
                                                           {QStringLiteral("consumables"), t.consumables}})},
        {QStringLiteral("temperature"), t.hasTemperature ? temperature(t.tempMin, t.tempMax) : QString()},
        {QStringLiteral("exposed"), exposed.join(QStringLiteral(", "))},
        {QStringLiteral("radiation"),
         t.radiation > 0
             ? text("fps.radiation_value", {{QStringLiteral("capacity"), num(t.radiation)},
                                            {QStringLiteral("rate"), num(t.radiationDissipation, 1)}})
             : QString()},
        {QStringLiteral("protection"), protectionRows},
        {QStringLiteral("pool"), num(body.pool)},
        {QStringLiteral("armorClass"), core ? core->armorClass() : QString()},
    };
    emit kitChanged();
}

QVariantMap FpsLoadoutController::compatibleItems(const QString &path) const
{
    const std::optional<Slot> slot = kit_.slot(path);
    if (!slot)
        return pickerTable({});
    QSet<const Item *> wanted;
    if (takesMagazines(*slot) && slot->parent.isEmpty())
        for (const Slot &s : kit_.layout())
            if (!s.parent.isEmpty() && takesMagazines(s))
                for (const Item *mag : kit_.compatible(s.path))
                    wanted.insert(mag);
    QVariantList matching, rest;
    for (const Item *item : kit_.compatible(path)) {
        QVariantMap entry = itemMap(*item);
        entry.insert(QStringLiteral("current"), item == slot->item);
        entry.insert(QStringLiteral("matches"), wanted.contains(item));
        (wanted.contains(item) ? matching : rest) << entry;
    }
    return pickerTable(matching + rest);
}

QVariantMap FpsLoadoutController::weaponReport(const QString &path, int modeIndex, double gravity,
                                               double zero, const QString &target, double range) const
{
    if (!catalog_)
        return {};
    const std::optional<WeaponStats> w = weaponAt(kit_, path);
    if (!w)
        return {};
    QVariantList modes;
    for (const ModeStats &m : w->modes)
        modes << QVariantMap{{QStringLiteral("name"), m.name}, {QStringLiteral("kind"), m.kind}};
    QVariantMap out{{QStringLiteral("name"), w->weapon->name},
                    {QStringLiteral("modes"), modes},
                    {QStringLiteral("zeroMax"), w->zeroMax},
                    {QStringLiteral("zeroStep"), w->zeroStep},
                    {QStringLiteral("hasAmmo"), w->ammo != nullptr}};
    if (w->modes.empty()) {
        out.insert(QStringLiteral("note"), text("fps.no_damage"));
        return out;
    }
    const ModeStats &m = w->modes[std::size_t(std::clamp(modeIndex, 0, int(w->modes.size()) - 1))];
    const double g = std::max(0.0, gravity) * kStandardGravity;
    const bool drops = w->gravity && g > 0;
    // Match the zeroing spin box, which clamps to the fitted optic's range.
    zero = w->zeroMax > 0 ? std::clamp(zero, 0.0, w->zeroMax) : 0;

    QVariantList rows;
    const auto add = [&](const char *key, const QString &value) {
        if (!value.isEmpty())
            rows << statRow(key, value);
    };
    if (m.beam) {
        add("fps.stat_dps", damageTypes(m.perShot));
        add("fps.stat_beam_range", metres(m.beamFull) + QStringLiteral(" / ") + metres(m.beamZero));
        if (w->capacity > 0 && m.beamDraw > 0)
            add("fps.stat_battery",
                text("fps.battery_value", {{QStringLiteral("rounds"), num(w->capacity)},
                                           {QStringLiteral("time"), seconds(w->capacity / m.beamDraw)}}));
    } else {
        add("fps.stat_per_shot", damageTypes(plus(m.perShot, m.blast)));
        if (m.pellets > 1)
            add("fps.stat_pellets", num(m.pellets));
        QString rate = num(m.rate) + QStringLiteral(" rpm");
        if (m.kind == u"Burst")
            rate = text("fps.rate_burst", {{QStringLiteral("rate"), num(m.rate)},
                                           {QStringLiteral("shots"), std::max(1, m.burst)},
                                           {QStringLiteral("cooldown"), seconds(m.burstCooldown)}});
        else if (m.kind == u"Charge")
            rate = text("fps.rate_charge", {{QStringLiteral("time"), seconds(m.chargeTime)},
                                            {QStringLiteral("cooldown"), seconds(m.chargeCooldown)}});
        add("fps.stat_fire_rate", rate);
        if (w->capacity > 0) {
            const int shots = int(w->capacity / std::max(1.0, m.ammoCost));
            add("fps.stat_magazine",
                text("fps.magazine_value",
                     {{QStringLiteral("rounds"), num(w->capacity)},
                      {QStringLiteral("name"), w->magazine ? w->magazine->name : QString()}}));
            add("fps.stat_mag_dump",
                text("fps.mag_dump_value", {{QStringLiteral("damage"), num(shots * m.alpha())},
                                            {QStringLiteral("time"), seconds(m.timeFor(shots))}}));
        } else if (!w->ammo) {
            add("fps.stat_magazine", text("fps.no_magazine"));
        }
        if (w->velocity > 0)
            add("fps.stat_velocity", num(w->velocity) + QStringLiteral(" m/s"));
        add("fps.stat_range", metres(w->range));
        add("fps.stat_drop", drops ? QString() : text("fps.no_drop"));
    }
    if (m.spreadMax > 0)
        add("fps.stat_spread", num(m.spreadMin, 2) + QStringLiteral("° – ") + num(m.spreadMax, 2) + u'°');
    if (std::abs(w->mods.recoil - 1) > 1e-6)
        add("fps.stat_recoil", change(w->mods.recoil));
    if (std::abs(w->mods.sound - 1) > 1e-6)
        add("fps.stat_noise", change(w->mods.sound));
    add("fps.stat_zoom",
        num(w->zoom, 1) + u'×' +
            (w->secondZoom > 0 ? QStringLiteral(" / ") + num(w->secondZoom, 1) + u'×' : QString()));
    if (w->adsTime > 0)
        add("fps.stat_ads", seconds(w->adsTime));
    add("fps.stat_mass", kg(w->mass));

    const std::vector<PartProtection> armor =
        target == u"mine" ? protection(kit_) : presetProtection(catalog_->body, target);
    const PartProtection *torso = findPart(armor, "Torso");
    const double pool = catalog_->body.pool;

    QVariantList table;
    const std::vector<double> distances =
        m.beam ? std::vector<double>{2, 5, 10, 15, 20, 25, 30}
               : std::vector<double>{10, 25, 50, 100, 200, 300, 500, 1000, 1500};
    for (const double d : distances) {
        if (d > w->range + 1e-6)
            break;
        const Damage hit = w->damageAt(m, d);
        const Kill k = torso ? toDown(m, hit, *torso, pool, w->capacity) : Kill();
        table << QVariantMap{
            {QStringLiteral("distance"), metres(d)},
            {QStringLiteral("damage"), num(hit.total(), hit.total() < 10 ? 2 : 1)},
            {QStringLiteral("aim"), drops ? offset(w->holdOver(d, zero, g)) : QStringLiteral("0")},
            {QStringLiteral("time"), m.beam ? QString() : seconds(w->flightTime(d))},
            {QStringLiteral("shots"), !k.possible ? QStringLiteral("–")
                                      : m.beam    ? seconds(k.seconds)
                                                  : QString::number(k.shots)}};
    }

    QVariantList kills;
    const Damage hit = w->damageAt(m, range);
    for (const PartGroup &pg : kPartGroups) {
        const PartProtection *p = findPart(armor, pg.key);
        if (!p)
            continue;
        const Kill k = toDown(m, hit, *p, pool, w->capacity);
        kills << QVariantMap{
            {QStringLiteral("label"), text(pg.labelKey)},
            {QStringLiteral("shots"), !k.possible || m.beam ? QString() : QString::number(k.shots)},
            {QStringLiteral("time"), k.possible ? seconds(k.seconds) : QStringLiteral("–")},
            {QStringLiteral("reload"), k.reload}};
    }
    out.insert(QStringLiteral("beam"), m.beam);
    out.insert(QStringLiteral("drops"), drops);
    out.insert(QStringLiteral("alpha"), m.beam ? QString() : num(m.alpha(), 1));
    out.insert(QStringLiteral("dps"), num(m.dps()));
    out.insert(QStringLiteral("rpm"), m.beam ? QString() : num(m.cyclic));
    out.insert(QStringLiteral("rows"), rows);
    out.insert(QStringLiteral("table"), table);
    out.insert(QStringLiteral("kills"), kills);
    out.insert(QStringLiteral("outOfRange"), range > w->range + 1e-6);
    return out;
}

QString FpsLoadoutController::stateFile() const
{
    return QDir(app().userDataRoot()).filePath(QStringLiteral("fps_loadouts.json"));
}

namespace {

QList<QPair<QString, QString>> readEntries(const QJsonArray &items)
{
    QList<QPair<QString, QString>> out;
    for (const QJsonValue &e : items) {
        const QJsonArray pair = e.toArray();
        if (pair.size() == 2)
            out.append({pair[0].toString(), pair[1].toString()});
    }
    return out;
}

QJsonArray writeEntries(const QList<QPair<QString, QString>> &entries)
{
    QJsonArray items;
    for (const auto &[path, id] : entries)
        items.append(QJsonArray{path, id});
    return items;
}

}

void FpsLoadoutController::loadState()
{
    savedKits_.clear();
    pending_.clear();
    cargo_ = 0;
    QFile f(stateFile());
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        pending_ = readEntries(root.value(QStringLiteral("current")).toArray());
        cargo_ = std::max(0.0, root.value(QStringLiteral("cargo")).toDouble());
        for (const QJsonValue &v : root.value(QStringLiteral("kits")).toArray()) {
            const QJsonObject o = v.toObject();
            SavedKit k{o.value(QStringLiteral("name")).toString(),
                       readEntries(o.value(QStringLiteral("items")).toArray()),
                       std::max(0.0, o.value(QStringLiteral("cargo")).toDouble())};
            if (!k.name.isEmpty())
                savedKits_.push_back(std::move(k));
        }
    }
    if (catalog_) {
        kit_ = Kit(*catalog_);
        kit_.apply(pending_);
        pending_.clear();
        refresh();
    }
}

void FpsLoadoutController::writeState() const
{
    QJsonArray kits;
    for (const SavedKit &k : savedKits_)
        kits.append(QJsonObject{{QStringLiteral("name"), k.name},
                                {QStringLiteral("cargo"), k.cargo},
                                {QStringLiteral("items"), writeEntries(k.items)}});
    const QJsonObject root{{QStringLiteral("version"), 1},
                           {QStringLiteral("cargo"), cargo_},
                           {QStringLiteral("current"), writeEntries(currentEntries())},
                           {QStringLiteral("kits"), kits}};
    QDir().mkpath(QFileInfo(stateFile()).absolutePath());
    QSaveFile f(stateFile());
    if (!f.open(QIODevice::WriteOnly)) {
        qCWarning(lcApp) << "cannot write" << stateFile();
        return;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!f.commit())
        qCWarning(lcApp) << "cannot write" << stateFile();
}

QStringList FpsLoadoutController::saved() const
{
    QStringList names;
    for (const SavedKit &k : savedKits_)
        names << k.name;
    names.sort(Qt::CaseInsensitive);
    return names;
}

void FpsLoadoutController::saveKit(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || !catalog_)
        return;
    SavedKit k{trimmed, kit_.entries(), cargo_};
    const auto same = std::find_if(savedKits_.begin(), savedKits_.end(), [&](const SavedKit &o) {
        return o.name.compare(trimmed, Qt::CaseInsensitive) == 0;
    });
    if (same != savedKits_.end())
        *same = std::move(k);
    else
        savedKits_.push_back(std::move(k));
    writeState();
    emit savedChanged();
}

void FpsLoadoutController::loadKit(const QString &name)
{
    if (!catalog_)
        return;
    for (const SavedKit &k : savedKits_) {
        if (k.name.compare(name, Qt::CaseInsensitive) != 0)
            continue;
        if (const int skipped = kit_.apply(k.items); skipped > 0)
            qCInfo(lcApp) << "fps kit" << k.name << ":" << skipped << "items no longer fit and were left out";
        cargo_ = k.cargo;
        changed();
        return;
    }
}

void FpsLoadoutController::deleteKit(const QString &name)
{
    const auto before = savedKits_.size();
    std::erase_if(savedKits_,
                  [&](const SavedKit &k) { return k.name.compare(name, Qt::CaseInsensitive) == 0; });
    if (savedKits_.size() != before) {
        writeState();
        emit savedChanged();
    }
}
