#pragma once

#include "core/loadout/Catalog.h"
#include "core/text/IniFile.h"

#include <QHash>
#include <QString>
#include <QStringList>

#include <atomic>
#include <optional>
#include <utility>
#include <vector>

// Personal (on-foot) equipment read from the game's DataForge records: armor,
// weapons, attachments, ammunition, and the player's health and encumbrance.
namespace core::fps {

using loadout::Damage;
using loadout::LoadoutEntry;
using loadout::Port;

enum class Kind {
    Undersuit,
    Helmet,
    Core,
    Arms,
    Legs,
    Backpack,
    Weapon,
    Gadget,
    Knife,
    Throwable,
    Optic,
    Barrel,
    Underbarrel,
    Magazine,
    Consumable,
    Deployable,
    Other,
};

bool isArmor(Kind kind);

// One projectile's ammunition.
struct Ammo
{
    QString id;
    Damage damage;
    // Per damage type: full damage out to dropStart metres, then dropPerMetre
    // less each metre, never below dropFloor.
    Damage dropStart, dropPerMetre, dropFloor;
    Damage explosion;
    double explosionRadius = 0;
    double speed = 0, lifetime = 0;
    bool gravity = true;
    double drag = 0;
    double penetration = 0;

    double range() const { return speed * lifetime; }
    Damage at(double metres) const;
};

struct FireMode
{
    QString name;
    QString kind; // Rapid, Single, Burst, Charge, Beam
    double fireRate = 0;
    int burst = 0;
    double burstCooldown = 0;
    double chargeTime = 0, chargeCooldown = 0, chargeDamage = 1;
    int pellets = 1;
    double damageMultiplier = 1;
    double ammoCost = 1;
    double spreadMin = 0, spreadMax = 0;
    // A beam does damage per second, in full out to beamFull metres and
    // fading to nothing at beamZero, drawing beamDraw ammo a second.
    Damage beamDps;
    double beamFull = 0, beamZero = 0, beamDraw = 0;
};

struct WeaponData
{
    std::vector<FireMode> modes;
    double zoom = 1, adsTime = 0;
    QString ammo;
    int capacity = 0;
};

// What an attachment does to the weapon it is fitted to. Every field is a
// multiplier except the zoom and zeroing values, which are 0 when unset.
struct Modifier
{
    double damage = 1, fireRate = 1, speed = 1, sound = 1;
    double spreadMin = 1, spreadMax = 1, recoil = 1;
    double zoom = 0, secondZoom = 0, adsTime = 1;
    double zeroMax = 0, zeroStep = 0;

    Modifier &operator*=(const Modifier &o);
};

struct ArmorData
{
    Damage resistance{1, 1, 1, 1, 1, 1};
    QString resistanceName;
    QStringList protects;
    double tempMin = 0, tempMax = 0;
    bool hasTemperature = false;
    double radiation = 0, radiationDissipation = 0;
};

struct Item
{
    QString id, guid;
    QString name, description, manufacturer, manufacturerCode;
    QString type, subType, itemClass;
    int size = 0, grade = 0;
    QStringList tags, requiredTags;
    double mass = 0;
    double storage = 0;
    bool named = false;
    bool listed = true;
    Kind kind = Kind::Other;
    std::vector<Port> ports;
    std::vector<LoadoutEntry> loadout;
    std::optional<WeaponData> weapon;
    std::optional<Modifier> modifier;
    std::optional<ArmorData> armor;
    QString magazineAmmo;
    int magazineCapacity = 0;
    Damage blast;
    double blastRadius = 0;

    QString gradeLetter() const;
    // Light, Medium or Heavy for armor, or empty.
    QString armorClass() const;
};

struct BodyPart
{
    QString key;
    double health = 0;
    double multiplier = 1, nakedMultiplier = 1;
};

struct Body
{
    double pool = 0;
    std::vector<BodyPart> parts;
    std::vector<std::pair<double, double>> speed;
    QHash<QString, Damage> resistances;

    const BodyPart *part(const QString &key) const;
    double speedFactor(double kilograms) const;
};

struct Catalog
{
    std::vector<Item> items;
    QHash<QString, int> byId, byGuid;
    QHash<QString, Ammo> ammo;
    Body body;
    bool hasArmorData = false;

    const Item *item(const QString &id) const;
    const Ammo *ammoFor(const QString &guid) const;
};

struct CatalogSources
{
    QString recordsDir;
    const IniMap *loc = nullptr;
};

Catalog buildCatalog(const CatalogSources &sources, const std::atomic<bool> *cancel = nullptr);

bool fits(const Port &port, const Item &item);

// A weapon or utility item whose name quotes a skin, as in P4-AR "Nightstalker"
// Rifle: a repaint of the plain item, with the same stats.
bool isSkin(const Item &item);

Kind kindOf(const QString &type, const QString &subType);

Damage scaled(const Damage &a, const Damage &b);

}
