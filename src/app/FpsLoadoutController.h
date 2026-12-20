#pragma once

#include "core/fps/Catalog.h"
#include "core/fps/Kit.h"

#include <QList>
#include <QObject>
#include <QPair>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>
#include <vector>

class AppController;

// The FPS Loadout page: a character's armor, weapons and gear, what they weigh
// and protect against, and how the weapons perform at range.
class FpsLoadoutController : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool hasArmorData READ hasArmorData NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList sections READ sections NOTIFY kitChanged)
    Q_PROPERTY(QVariantMap summary READ summary NOTIFY kitChanged)
    Q_PROPERTY(QVariantList weapons READ weapons NOTIFY kitChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY kitChanged)
    Q_PROPERTY(double cargo READ cargo WRITE setCargo NOTIFY kitChanged)
    Q_PROPERTY(QStringList saved READ saved NOTIFY savedChanged)

public:
    explicit FpsLoadoutController(QObject *parent = nullptr);

    bool active() const { return active_; }
    void setActive(bool active);
    QString status() const { return status_; }
    bool hasArmorData() const { return catalog_ && catalog_->hasArmorData; }
    QVariantList sections() const { return sections_; }
    QVariantMap summary() const { return summary_; }
    QVariantList weapons() const { return weapons_; }
    bool empty() const { return kit_.empty(); }
    double cargo() const { return cargo_; }
    void setCargo(double kilograms);
    QStringList saved() const;

    // The items that fit a slot, as a pickerTable() of their stats.
    Q_INVOKABLE QVariantMap compatibleItems(const QString &path) const;
    Q_INVOKABLE void setItem(const QString &path, const QString &itemId);
    Q_INVOKABLE void clearKit();
    Q_INVOKABLE int fillMagazines();
    Q_INVOKABLE void saveKit(const QString &name);
    Q_INVOKABLE void loadKit(const QString &name);
    Q_INVOKABLE void deleteKit(const QString &name);
    // Everything the Firepower panel shows for one weapon and fire mode.
    // `gravity` is in g; `zero` in metres (0 for no zeroing); `target` is a
    // protection preset or "mine"; `range` is where the time-to-down applies.
    Q_INVOKABLE QVariantMap weaponReport(const QString &path, int mode, double gravity, double zero,
                                         const QString &target, double range) const;
    Q_INVOKABLE void reload();
    Q_INVOKABLE void extractGameData();

signals:
    void activeChanged();
    void statusChanged();
    void catalogChanged();
    void kitChanged();
    void savedChanged();

private:
    struct SavedKit
    {
        QString name;
        QList<QPair<QString, QString>> items;
        double cargo = 0;
    };

    AppController &app() const;
    QString sourceKey() const;
    void sourcesChanged();
    void build();
    void setStatus(const QString &status);
    void refresh();
    void changed();
    QVariantMap itemMap(const core::fps::Item &item) const;
    QVariantList statsOf(const core::fps::Item &item) const;
    QString slotLabel(const core::fps::Slot &slot) const;
    QList<QPair<QString, QString>> currentEntries() const;
    void loadState();
    void writeState() const;
    QString stateFile() const;

    std::shared_ptr<const core::fps::Catalog> catalog_;
    core::fps::Kit kit_;
    QList<QPair<QString, QString>> pending_;
    double cargo_ = 0;
    std::vector<SavedKit> savedKits_;
    QVariantList sections_, weapons_;
    QVariantMap summary_;
    QString status_ = QStringLiteral("loading");
    QString builtKey_;
    bool active_ = false;
    bool building_ = false;
};
