#pragma once

#include "core/fps/Kit.h"

#include <QString>

#include <optional>
#include <vector>

namespace core::fps {

inline constexpr double kStandardGravity = 9.80665;

struct ModeStats
{
    QString name, kind;
    double rate = 0;
    double cyclic = 0;
    Damage perShot;
    Damage blast;
    int pellets = 1;
    double ammoCost = 1;
    double spreadMin = 0, spreadMax = 0;
    int burst = 0;
    double burstCooldown = 0, chargeTime = 0, chargeCooldown = 0;
    double damageFactor = 1;
    // Beams: perShot is damage per second.
    bool beam = false;
    double beamFull = 0, beamZero = 0, beamDraw = 0;

    double alpha() const { return beam ? 0 : perShot.total() + blast.total(); }
    double dps() const { return beam ? perShot.total() : alpha() * cyclic / 60.0; }
    // The share of a beam's damage left at `metres`.
    double beamFactor(double metres) const;
    // Seconds from the first trigger pull to the n-th shot leaving the barrel.
    double timeFor(int shots) const;
};

struct WeaponStats
{
    QString path;
    const Item *weapon = nullptr;
    const Item *magazine = nullptr;
    const Ammo *ammo = nullptr;
    Modifier mods;
    std::vector<ModeStats> modes;
    int capacity = 0;
    double mass = 0;
    double velocity = 0, range = 0, drag = 0;
    bool gravity = false;
    double zoom = 1, secondZoom = 0, adsTime = 0;
    double zeroMax = 0, zeroStep = 0;

    // Per shot, or per second for a beam.
    Damage damageAt(const ModeStats &mode, double metres) const;
    // Seconds to reach `metres`, or infinity when the round expires or stops first.
    double flightTime(double metres) const;
    // How far the round has fallen below the bore line at `metres`.
    double drop(double metres, double gravity) const;
    // How far below the point of aim the round lands with the sight zeroed
    // at `zero` metres (or not zeroed, when 0).
    double holdOver(double metres, double zero, double gravity) const;
};

// `weapon` firing from `magazine`, or from its built-in ammo when there is none,
// with its attachments' combined `mods` and its `optic`. Mass is the weapon's own.
WeaponStats weaponStats(const Catalog &catalog, const Item &weapon, const Item *magazine = nullptr,
                        const Modifier &mods = {}, const Item *optic = nullptr);
// The weapon mounted at `mount` with everything attached to it in `kit`.
std::optional<WeaponStats> weaponAt(const Kit &kit, const QString &mount);
std::vector<WeaponStats> weapons(const Kit &kit);

// Damage types that take health; distortion and stun do not.
double healthDamage(const Damage &d);

struct PartProtection
{
    QString key;
    double bodyMultiplier = 1;
    Damage armor{1, 1, 1, 1, 1, 1};
    bool covered = false;

    double taken(const Damage &hit) const { return healthDamage(scaled(hit, armor)) * bodyMultiplier; }
};

// Each body part's protection: the multipliers of every piece covering it,
// stacked, and the body's damage multiplier (higher when nothing covers it).
std::vector<PartProtection> protection(const Kit &kit);
// The same for a stock target: "none", "undersuit", "light", "medium" or "heavy".
std::vector<PartProtection> presetProtection(const Body &body, const QString &preset);

struct Kill
{
    int shots = 0;
    double seconds = 0;
    bool possible = false;
    bool reload = false;
};
Kill toDown(const ModeStats &mode, const Damage &hit, const PartProtection &part, double pool, int capacity);

struct KitTotals
{
    double mass = 0, armorMass = 0, weaponMass = 0, ammoMass = 0, gearMass = 0;
    double storage = 0;
    bool hasTemperature = false;
    double tempMin = 0, tempMax = 0;
    QStringList exposed;
    double radiation = 0, radiationDissipation = 0;
    int magazines = 0, throwables = 0, consumables = 0;
};
KitTotals totals(const Kit &kit);

}
