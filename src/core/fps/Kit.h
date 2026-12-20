#pragma once

#include "core/fps/Catalog.h"

#include <QHash>
#include <QList>
#include <QPair>
#include <QString>

#include <optional>
#include <vector>

namespace core::fps {

// A place on the character an item can go. Paths are stable across armor
// changes: armor slots by name ("undersuit", "core", ...), carry ports by port
// name ("wep_stocked_2", "magazine_attach_1"), and weapon attachments under
// their weapon's port ("wep_stocked_2/optics_attach").
struct Slot
{
    QString path;
    QString parent;
    QString provider;
    Port port;
    const Item *item = nullptr;
    bool armor = false;
};

// The armor slots, innermost first.
const QStringList &armorSlots();

// What a slot is for: armor, weapons (a weapon or one of its attachments),
// ammo, throwables, utility or medical.
QString groupOf(const Slot &slot);
// Whether a slot takes magazines.
bool takesMagazines(const Slot &slot);

class Kit
{
public:
    Kit() = default;
    explicit Kit(const Catalog &catalog) : catalog_(&catalog) {}

    const Catalog *catalog() const { return catalog_; }

    // Every slot the equipped armor offers, armor first, then carry ports
    // (each followed by its weapon's attachments).
    std::vector<Slot> layout() const;
    std::optional<Slot> slot(const QString &path) const;
    const Item *item(const QString &path) const;
    bool empty() const { return items_.isEmpty(); }

    // Puts the item in the slot, or empties it when itemId is empty. A weapon
    // put in with `defaults` comes with the magazine and attachments it ships
    // with. Anything left without a slot, or no longer fitting, is removed.
    bool setItem(const QString &path, const QString &itemId, bool defaults = true);
    std::vector<const Item *> compatible(const QString &path) const;
    // Fills empty magazine pouches with magazines for the carried weapons.
    int fillMagazines();
    void clear() { items_.clear(); }

    QList<QPair<QString, QString>> entries() const;
    // Rebuilds the kit from entries(); returns how many no longer fit.
    int apply(const QList<QPair<QString, QString>> &entries);

private:
    void prune();

    const Catalog *catalog_ = nullptr;
    QHash<QString, const Item *> items_;
};

}
