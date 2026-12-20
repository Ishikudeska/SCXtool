#include "core/fps/Catalog.h"
#include "core/fps/Kit.h"
#include "core/fps/Performance.h"
#include "core/text/IniFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

using namespace core;
using namespace core::fps;

namespace {

void writeFile(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        qFatal("cannot open %s", qPrintable(path));
    f.write(bytes);
}

QByteArray guid(int n)
{
    return QStringLiteral("00000000-0000-0000-0000-%1").arg(n, 12, 10, QLatin1Char('0')).toUtf8();
}

QByteArray damage(const char *attrs)
{
    return "<DamageInfo " + QByteArray(attrs) + " />";
}

QByteArray port(const char *name, int min, int max, const QByteArray &types, const char *extra = "")
{
    return "<SItemPortDef Name=\"" + QByteArray(name) +
           "\" DisplayName=\"@LOC_EMPTY\" Flags=\"\" MinSize=\"" + QByteArray::number(min) + "\" MaxSize=\"" +
           QByteArray::number(max) + "\" " + extra + "><Types>" + types + "</Types></SItemPortDef>";
}

QByteArray type(const char *t, std::initializer_list<const char *> subTypes = {})
{
    QByteArray out = "<SItemPortDefTypes Type=\"" + QByteArray(t) + "\">";
    if (subTypes.size() > 0) {
        out += "<SubTypes>";
        for (const char *s : subTypes)
            out += "<Enum value=\"" + QByteArray(s) + "\" />";
        out += "</SubTypes>";
    }
    return out + "</SItemPortDefTypes>";
}

QByteArray ports(const QByteArray &defs)
{
    return "<SItemPortContainerComponentParams><Ports>" + defs +
           "</Ports></SItemPortContainerComponentParams>";
}

QByteArray item(const char *id, int ref, const char *itemType, const char *subType, int size, double mass,
                const QByteArray &components, const char *tags = "")
{
    // Duplicate the attribute order the game writes: Type, SubType, Size.
    return "<EntityClassDefinition." + QByteArray(id) + " __type=\"EntityClassDefinition\" __ref=\"" +
           guid(ref) + "\">\n<Components>\n<SAttachableComponentParams><AttachDef Type=\"" + itemType +
           "\" SubType=\"" + subType + "\" Size=\"" + QByteArray::number(size) +
           "\" Grade=\"1\" Manufacturer=\"" + guid(900) + "\" Tags=\"" + tags +
           "\"><Localization Name=\"@name_" + id +
           "\" ShortName=\"@LOC_EMPTY\" Description=\"@LOC_EMPTY\" "
           "/></AttachDef></SAttachableComponentParams>\n"
           "<SEntityPhysicsControllerParams><PhysType><SEntityRigidPhysicsControllerParams Mass=\"" +
           QByteArray::number(mass) + "\" /></PhysType></SEntityPhysicsControllerParams>\n" + components +
           "\n</Components>\n</EntityClassDefinition." + id + ">\n";
}

QByteArray suitArmor(int resistance, std::initializer_list<int> parts, double tempMin, double tempMax)
{
    QByteArray refs;
    for (int p : parts)
        refs += "<Reference value=\"" + guid(p) + "\" />";
    return "<SCItemSuitArmorParams damageResistance=\"" + guid(resistance) + "\"><protectedBodyParts>" +
           refs +
           "</protectedBodyParts></SCItemSuitArmorParams><SCItemClothingParams><TemperatureResistance "
           "MinResistance=\"" +
           QByteArray::number(tempMin) + "\" MaxResistance=\"" + QByteArray::number(tempMax) +
           "\" /><RadiationResistance MaximumRadiationCapacity=\"1000\" RadiationDissipationRate=\"10\" />"
           "</SCItemClothingParams>";
}

QByteArray resistance(const char *name, int ref, double mult)
{
    const QByteArray m = QByteArray::number(mult);
    return "<DamageResistanceMacro." + QByteArray(name) + " __type=\"DamageResistanceMacro\" __ref=\"" +
           guid(ref) + "\"><damageResistance><PhysicalResistance Multiplier=\"" + m +
           "\" /><EnergyResistance Multiplier=\"" + m + "\" /><DistortionResistance Multiplier=\"" + m +
           "\" /><ThermalResistance Multiplier=\"" + m + "\" /><BiochemicalResistance Multiplier=\"" + m +
           "\" /><StunResistance Multiplier=\"0.5\" /></damageResistance></DamageResistanceMacro." + name +
           ">";
}

QByteArray bodyPart(const char *name, int ref, const char *stat)
{
    return "<BodyPart." + QByteArray(name) + " partHealthStat=\"" + stat + "\" __type=\"BodyPart\" __ref=\"" +
           guid(ref) + "\" />";
}

QByteArray launcher(int pellets, double spreadMax)
{
    return "<launchParams><SProjectileLauncher pelletCount=\"" + QByteArray::number(pellets) +
           "\" damageMultiplier=\"1\" ammoCost=\"1\"><spreadParams min=\"0.2\" max=\"" +
           QByteArray::number(spreadMax) + "\" /></SProjectileLauncher></launchParams>";
}

QByteArray ammo(const char *id, int ref, double speed, double lifetime, bool gravity, const char *hit,
                const QByteArray &drop = {})
{
    return "<AmmoParams." + QByteArray(id) + " speed=\"" + QByteArray::number(speed) + "\" lifetime=\"" +
           QByteArray::number(lifetime) + "\" __type=\"AmmoParams\" __ref=\"" + guid(ref) +
           "\"><physicsControllerParams><SEntityPhysicsControllerParams><PhysType>"
           "<SEntityParticlePhysicsControllerParams Mass=\"0.05\" airResistance=\"0\" disableGravity=\"" +
           (gravity ? "0" : "1") +
           "\" /></PhysType></SEntityPhysicsControllerParams></physicsControllerParams><projectileParams>"
           "<BulletProjectileParams><damage>" +
           damage(hit) + "</damage>" + drop + "</BulletProjectileParams></projectileParams></AmmoParams." +
           id + ">";
}

const char *const kLoc = R"x(name_US=Test Undersuit
name_HELMET=Test Helmet
name_CORE=Test Core
name_ARMS=Test Arms
name_LEGS=Test Legs
name_PACK=Test Pack
name_BIGPACK=Huge Pack
name_RIFLE=Test Rifle
name_RIFLE_TEST=Test Rifle Prototype
name_PISTOL=Test Pistol
name_BEAMER=Test Beamer
name_RIFLE_MAG=Rifle Magazine
name_PISTOL_MAG=Pistol Magazine
name_BEAM_MAG=Beam Battery
name_SCOPE=Test Scope
name_SUPPRESSOR=Test Suppressor
name_GILDED=Test "Gilded" Rifle
name_RUBY=Test “Ruby” Pistol
name_SCOPE_GOLD=Test "Gold" Scope
name_FRAG=Test Frag
name_MEDPEN=Test MedPen
mfr_acme=Acme Industries
FireMode_Rapid=[AUTO]
FireMode_Burst=[BURST]
)x";

struct Fixture
{
    QTemporaryDir dir;
    IniMap loc;
    Catalog catalog;

    Fixture()
    {
        const QString r = dir.filePath(QStringLiteral("records"));
        const auto at = [&](const char *rel) { return r + u'/' + QLatin1StringView(rel); };
        writeFile(at("scitemmanufacturer/acme.xml"),
                  "<SCItemManufacturer.ACME Code=\"ACM\" __type=\"SCItemManufacturer\" __ref=\"" + guid(900) +
                      "\"><Localization Name=\"@mfr_acme\" /></SCItemManufacturer.ACME>");

        writeFile(at("damage/lightarmor.xml"), resistance("LightArmor", 700, 0.8));
        writeFile(at("damage/mediumarmor.xml"), resistance("MediumArmor", 702, 0.7));
        writeFile(at("damage/undersuitarmor.xml"), resistance("UndersuitArmor", 701, 0.95));
        const QString parts = r + QStringLiteral("/actorhealthcomponent/bodymapping/bodypart/");
        writeFile(parts + QStringLiteral("head.xml"), bodyPart("head", 710, "HealthHead"));
        writeFile(parts + QStringLiteral("torso.xml"), bodyPart("torso", 711, "HealthTorso"));
        writeFile(parts + QStringLiteral("leftarm.xml"), bodyPart("leftarm", 712, "HealthLeftArm"));
        writeFile(parts + QStringLiteral("leftleg.xml"), bodyPart("leftleg", 713, "HealthLeftLeg"));
        const auto config = [](double m, double naked, int part) {
            return "<BodyPartConfig damageMultiplier=\"" + QByteArray::number(m) +
                   "\" nakedDamageMultiplier=\"" + QByteArray::number(naked) +
                   "\"><bodyParts><Reference value=\"" + guid(part) + "\" /></bodyParts></BodyPartConfig>";
        };
        writeFile(at("actorhealthcomponent/healthconfig/healthconfig_player.xml"),
                  "<BodyHealthConfig.HealthConfig_Player __type=\"BodyHealthConfig\" __ref=\"" + guid(714) +
                      "\"><bodyPartConfigs>" + config(1, 2, 711) + config(1.5, 4, 710) +
                      config(0.8, 1.5, 712) + config(0.8, 1.5, 713) +
                      "</bodyPartConfigs></BodyHealthConfig.HealthConfig_Player>");
        const auto stat = [](const char *t, int max) {
            return "<ActorStatData statType=\"" + QByteArray(t) + "\" maximumStatValue=\"" +
                   QByteArray::number(max) + "\" />";
        };
        writeFile(at("actorstatuscomponent/playerstatus.xml"),
                  "<ActorStatusComponent.PlayerStatus __type=\"ActorStatusComponent\" __ref=\"" + guid(715) +
                      "\"><speedThresholds><SpeedThreshold inventoryWeight=\"100\" speedFactor=\"0.6\" />"
                      "<SpeedThreshold inventoryWeight=\"10\" speedFactor=\"0.98\" "
                      "/></speedThresholds><actorStats>" +
                      stat("Stun", 200) + stat("HealthPool", 70) + stat("HealthHead", 10) +
                      stat("HealthTorso", 20) + stat("HealthLeftArm", 12) + stat("HealthLeftLeg", 16) +
                      "</actorStats></ActorStatusComponent.PlayerStatus>");
        writeFile(at("inventorycontainers/armor/core.xml"),
                  "<InventoryContainer.core __type=\"InventoryContainer\" __ref=\"" + guid(720) +
                      "\"><inventoryType><InventoryClosedContainerType><capacity><SMicroCargoUnit "
                      "microSCU=\"7500\" />"
                      "</capacity></InventoryClosedContainerType></inventoryType></InventoryContainer.core>");

        writeFile(at("ammoparams/fps/rifle_ammo.xml"),
                  ammo("RIFLE_AMMO", 730, 500, 2, true, "DamagePhysical=\"10\"",
                       "<damageDropParams><BulletDamageDropParams><damageDropMinDistance>" +
                           damage("DamagePhysical=\"50\"") + "</damageDropMinDistance><damageDropPerMeter>" +
                           damage("DamagePhysical=\"0.1\"") + "</damageDropPerMeter><damageDropMinDamage>" +
                           damage("DamagePhysical=\"6\"") +
                           "</damageDropMinDamage></BulletDamageDropParams></damageDropParams>"));
        writeFile(at("ammoparams/fps/energy_ammo.xml"),
                  ammo("ENERGY_AMMO", 731, 1000, 1, false, "DamageEnergy=\"20\""));

        const QString armor = r + QStringLiteral("/entities/scitem/characters/human/armor/pu_armor/");
        const QByteArray weaponTypes = type("WeaponPersonal", {"Medium", "Large"});
        writeFile(armor + QStringLiteral("undersuit/us.xml"),
                  item("US", 800, "Char_Armor_Undersuit", "UNDEFINED", 1, 2,
                       suitArmor(701, {711, 712, 713}, -30, 60) +
                           ports(port("Armor_Helmet", 1, 1, type("Char_Armor_Helmet")) +
                                 port("Armor_Torso", 1, 1, type("Char_Armor_Torso")) +
                                 port("Armor_Arms", 1, 1, type("Char_Armor_Arms")) +
                                 port("Armor_Legs", 1, 1, type("Char_Armor_Legs")) +
                                 port("wep_stocked_3", 2, 5, weaponTypes) +
                                 port("magazine_attach_1", 1, 1, type("WeaponAttachment", {"Magazine"})) +
                                 port("wep_sidearm", 1, 1, type("WeaponPersonal", {"Small"})) +
                                 port("helmethook_attach", 1, 1, type("Char_Armor_Helmet")) +
                                 port("medPen_attach_1", 1, 1, type("FPS_Consumable")))));
        writeFile(armor + QStringLiteral("light/helmet.xml"),
                  item("HELMET", 801, "Char_Armor_Helmet", "Light", 1, 1.5, suitArmor(700, {710}, -40, 80)));
        writeFile(armor + QStringLiteral("light/core.xml"),
                  item("CORE", 802, "Char_Armor_Torso", "Light", 1, 7.4,
                       suitArmor(700, {711}, -50, 90) +
                           "<SCItemInventoryContainerComponentParams containerParams=\"" + guid(720) +
                           "\" />" +
                           ports(port("wep_stocked_3", 2, 5, weaponTypes) +
                                 port("magazine_attach_1", 1, 1, type("WeaponAttachment", {"Magazine"})) +
                                 port("magazine_attach_2", 1, 1, type("WeaponAttachment", {"Magazine"})) +
                                 port("grenade_attach_1", 1, 1, type("WeaponPersonal", {"Grenade"})) +
                                 port("backpack", 1, 1, type("Char_Armor_Backpack"),
                                      "RequiredPortTags=\"$backpack\""))));
        writeFile(armor + QStringLiteral("light/arms.xml"),
                  item("ARMS", 804, "Char_Armor_Arms", "Light", 1, 1.3, suitArmor(700, {712}, -50, 90)));
        writeFile(armor + QStringLiteral("light/legs.xml"),
                  item("LEGS", 803, "Char_Armor_Legs", "Light", 1, 1.3,
                       suitArmor(700, {713}, -50, 90) +
                           ports(port("wep_sidearm", 1, 1, type("WeaponPersonal", {"Small"})) +
                                 port("medPen_attach_1", 1, 1, type("FPS_Consumable")))));
        writeFile(
            armor + QStringLiteral("light/pack.xml"),
            item("PACK", 805, "Char_Armor_Backpack", "Personal", 1, 2,
                 ports(port("wep_stocked_2", 2, 4, weaponTypes) + port("wep_stocked_3", 2, 5, weaponTypes)),
                 "backpack"));
        writeFile(armor + QStringLiteral("heavy/bigpack.xml"),
                  item("BIGPACK", 806, "Char_Armor_Backpack", "Personal", 3, 8, {}, "backpack"));

        const QString weapons = r + QStringLiteral("/entities/scitem/weapons/");
        const auto weaponParams = [](const QByteArray &actions) {
            return "<SCItemWeaponComponentParams><aimAction><SWeaponActionAimSimpleParams zoomScale=\"1.4\" "
                   "zoomTime=\"0.25\" /></aimAction><fireActions>" +
                   actions + "</fireActions></SCItemWeaponComponentParams>";
        };
        const auto loadout = [](const char *magazine) {
            return "<SEntityComponentDefaultLoadoutParams><loadout><SItemPortLoadoutManualParams><entries>"
                   "<SItemPortLoadoutEntryParams itemPortName=\"magazine_attach\" entityClassName=\"" +
                   QByteArray(magazine) +
                   "\" /></entries></SItemPortLoadoutManualParams></loadout>"
                   "</SEntityComponentDefaultLoadoutParams>";
        };
        const QByteArray rifleActions =
            "<SWeaponActionFireRapidParams name=\"Rapid\" localisedName=\"@FireMode_Rapid\" "
            "fireRate=\"600\">" +
            launcher(1, 3) +
            "</SWeaponActionFireRapidParams>"
            "<SWeaponActionFireBurstParams name=\"Burst\" localisedName=\"@FireMode_Burst\" shotCount=\"3\" "
            "fireRate=\"900\" cooldownTime=\"0.25\">" +
            launcher(1, 2) +
            "</SWeaponActionFireBurstParams>"
            "<SWeaponActionFireChargedParams name=\"Charge\" chargeTime=\"1\" cooldownTime=\"0.5\">"
            "<maxChargeModifier damageMultiplier=\"2\" burstShots=\"0\" /><weaponAction>"
            "<SWeaponActionFireSingleParams name=\"Single\" fireRate=\"60\">" +
            launcher(1, 1) +
            "</SWeaponActionFireSingleParams></weaponAction></SWeaponActionFireChargedParams>";
        const QByteArray rifleBody =
            weaponParams(rifleActions) + loadout("RIFLE_MAG") +
            ports(port("magazine_attach", 1, 1, type("WeaponAttachment", {"Magazine"}),
                       "RequiredPortTags=\"rifle_mag\"") +
                  port("optics_attach", 1, 2, type("WeaponAttachment", {"IronSight"})) +
                  port("barrel_attach", 1, 1, type("WeaponAttachment", {"Barrel"}),
                       "RequiredPortTags=\"FPS_Barrel ballistic_attach\"") +
                  port("item_grab", 0, 0, type("WeaponAttachment")));
        writeFile(weapons + QStringLiteral("fps_weapons/rifle.xml"),
                  item("RIFLE", 810, "WeaponPersonal", "Medium", 2, 3, rifleBody));
        writeFile(weapons + QStringLiteral("fps_weapons/rifle_test.xml"),
                  item("RIFLE_TEST", 813, "WeaponPersonal", "Medium", 2, 3, rifleBody));
        writeFile(weapons + QStringLiteral("fps_weapons/pistol.xml"),
                  item("PISTOL", 811, "WeaponPersonal", "Small", 1, 1,
                       weaponParams("<SWeaponActionFireSingleParams name=\"Single\" fireRate=\"300\">" +
                                    launcher(1, 1) + "</SWeaponActionFireSingleParams>") +
                           loadout("PISTOL_MAG") +
                           ports(port("magazine_attach", 1, 1, type("WeaponAttachment", {"Magazine"}),
                                      "RequiredPortTags=\"pistol_mag\""))));
        writeFile(weapons + QStringLiteral("fps_weapons/beamer.xml"),
                  item("BEAMER", 812, "WeaponPersonal", "Medium", 2, 2.5,
                       weaponParams("<SWeaponActionFireBeamParams name=\"Beam\" fullDamageRange=\"10\" "
                                    "zeroDamageRange=\"20\" maxEnergyDraw=\"5\"><damagePerSecond>" +
                                    damage("DamageEnergy=\"100\"") +
                                    "</damagePerSecond></SWeaponActionFireBeamParams>") +
                           loadout("BEAM_MAG") +
                           ports(port("magazine_attach", 1, 1, type("WeaponAttachment", {"Magazine"}),
                                      "RequiredPortTags=\"beam_mag\""))));
        writeFile(weapons + QStringLiteral("fps_weapons/dev/devgun.xml"),
                  item("DEVGUN", 814, "WeaponPersonal", "Medium", 2, 3, rifleBody));
        // Skins of the rifle and the pistol, and of an optic, which is not left out.
        writeFile(weapons + QStringLiteral("fps_weapons/gilded.xml"),
                  item("GILDED", 815, "WeaponPersonal", "Medium", 2, 3, rifleBody));
        writeFile(weapons + QStringLiteral("fps_weapons/ruby.xml"),
                  item("RUBY", 816, "WeaponPersonal", "Small", 1, 1, rifleBody));
        writeFile(weapons + QStringLiteral("weapon_modifier/scope_gold.xml"),
                  item("SCOPE_GOLD", 832, "WeaponAttachment", "IronSight", 2, 0.1, ""));
        const auto magazine = [](int ammoRef, int count) {
            return "<SAmmoContainerComponentParams maxAmmoCount=\"" + QByteArray::number(count) +
                   "\" ammoParamsRecord=\"" + guid(ammoRef) + "\" />";
        };
        writeFile(
            weapons + QStringLiteral("magazines/rifle_mag.xml"),
            item("RIFLE_MAG", 820, "WeaponAttachment", "Magazine", 1, 0.5, magazine(730, 30), "rifle_mag"));
        writeFile(weapons + QStringLiteral("magazines/pistol_mag.xml"),
                  item("PISTOL_MAG", 821, "WeaponAttachment", "Magazine", 1, 0.25, magazine(731, 12),
                       "pistol_mag"));
        writeFile(
            weapons + QStringLiteral("magazines/beam_mag.xml"),
            item("BEAM_MAG", 822, "WeaponAttachment", "Magazine", 1, 0.4, magazine(731, 50), "beam_mag"));
        writeFile(
            weapons + QStringLiteral("weapon_modifier/scope.xml"),
            item("SCOPE", 830, "WeaponAttachment", "IronSight", 2, 0.1,
                 "<SWeaponModifierComponentParams><modifier><weaponStats><aimModifier zoomScale=\"4\" "
                 "secondZoomScale=\"1\" zoomTimeScale=\"1.25\" /></weaponStats></modifier><zeroingParams>"
                 "<SWeaponZeroingParams maxRange=\"500\" rangeIncrement=\"100\" /></zeroingParams>"
                 "</SWeaponModifierComponentParams>"));
        writeFile(
            weapons + QStringLiteral("weapon_modifier/suppressor.xml"),
            item("SUPPRESSOR", 831, "WeaponAttachment", "Barrel", 1, 0.1,
                 "<SWeaponModifierComponentParams><modifier><weaponStats damageMultiplier=\"0.9\" "
                 "soundRadiusMultiplier=\"0.4\"><recoilModifier fireRecoilStrengthMultiplier=\"0.7\" />"
                 "<spreadModifier minMultiplier=\"0.8\" maxMultiplier=\"0.5\" /></weaponStats></modifier>"
                 "</SWeaponModifierComponentParams>",
                 "FPS_Barrel ballistic_attach"));
        writeFile(
            weapons + QStringLiteral("throwable/frag.xml"),
            item("FRAG", 840, "WeaponPersonal", "Grenade", 1, 0.4,
                 "<EntityComponentTriggerableDevicesParams><explosionParams minRadius=\"2\" maxRadius=\"5\">"
                 "<damage>" +
                     damage("DamagePhysical=\"100\"") +
                     "</damage></explosionParams>"
                     "</EntityComponentTriggerableDevicesParams>"));
        writeFile(r + QStringLiteral("/entities/scitem/consumables/medpen.xml"),
                  item("MEDPEN", 841, "FPS_Consumable", "Medical", 1, 0.1, {}));

        const QString iniPath = dir.filePath(QStringLiteral("base.ini"));
        writeFile(iniPath, kLoc);
        loc = loadIni(iniPath);
        catalog = buildCatalog({r, &loc});
    }

    const Item &get(const char *id) const
    {
        const Item *i = catalog.item(QString::fromLatin1(id));
        if (!i)
            qFatal("no item %s", id);
        return *i;
    }
};

bool near(double a, double b, double tolerance = 1e-6)
{
    return std::abs(a - b) <= tolerance * std::max(1.0, std::abs(b));
}

QString at(const Kit &kit, const char *path)
{
    const Item *i = kit.item(QString::fromLatin1(path));
    return i ? i->id : QString();
}

QStringList paths(const Kit &kit)
{
    QStringList out;
    for (const Slot &s : kit.layout())
        out << s.path;
    return out;
}

QString provider(const Kit &kit, const char *path)
{
    const auto s = kit.slot(QString::fromLatin1(path));
    return s ? s->provider : QStringLiteral("<none>");
}

const PartProtection &part(const std::vector<PartProtection> &parts, const char *key)
{
    for (const PartProtection &p : parts)
        if (p.key == QLatin1StringView(key))
            return p;
    qFatal("no part %s", key);
}

Kit lightKit(const Catalog &catalog)
{
    Kit kit(catalog);
    for (const auto &[path, id] :
         {std::pair{"undersuit", "US"}, std::pair{"core", "CORE"}, std::pair{"helmet", "HELMET"}})
        if (!kit.setItem(QString::fromLatin1(path), QString::fromLatin1(id)))
            qFatal("cannot equip %s", id);
    return kit;
}

}

class TestFps : public QObject
{
    Q_OBJECT

private slots:
    void readsItems()
    {
        const Fixture f;
        QVERIFY(f.catalog.hasArmorData);
        QVERIFY(!f.catalog.item(QStringLiteral("DEVGUN")));

        const Item &rifle = f.get("RIFLE");
        QCOMPARE(rifle.kind, Kind::Weapon);
        QCOMPARE(rifle.name, QStringLiteral("Test Rifle"));
        QCOMPARE(rifle.manufacturer, QStringLiteral("Acme Industries"));
        QCOMPARE(rifle.mass, 3.0);
        QVERIFY(rifle.listed);
        QVERIFY(!f.get("RIFLE_TEST").listed);
        QVERIFY(rifle.weapon);
        QCOMPARE(rifle.weapon->zoom, 1.4);
        QCOMPARE(rifle.weapon->modes.size(), std::size_t(3));
        const FireMode &rapid = rifle.weapon->modes[0];
        QCOMPARE(rapid.name, QStringLiteral("AUTO"));
        QCOMPARE(rapid.kind, QStringLiteral("Rapid"));
        QCOMPARE(rapid.fireRate, 600.0);
        QCOMPARE(rapid.spreadMax, 3.0);
        const FireMode &burst = rifle.weapon->modes[1];
        QCOMPARE(burst.kind, QStringLiteral("Burst"));
        QCOMPARE(burst.burst, 3);
        QCOMPARE(burst.burstCooldown, 0.25);
        const FireMode &charge = rifle.weapon->modes[2];
        QCOMPARE(charge.kind, QStringLiteral("Charge"));
        QCOMPARE(charge.name, QStringLiteral("Charge"));
        QCOMPARE(charge.fireRate, 60.0);
        QCOMPARE(charge.chargeTime, 1.0);
        QCOMPARE(charge.chargeDamage, 2.0);

        const Item &beamer = f.get("BEAMER");
        QCOMPARE(beamer.weapon->modes.size(), std::size_t(1));
        QCOMPARE(beamer.weapon->modes[0].kind, QStringLiteral("Beam"));
        QCOMPARE(beamer.weapon->modes[0].beamDps.energy, 100.0);
        QCOMPARE(beamer.weapon->modes[0].beamZero, 20.0);

        const Item &mag = f.get("RIFLE_MAG");
        QCOMPARE(mag.kind, Kind::Magazine);
        QCOMPARE(mag.magazineCapacity, 30);
        QVERIFY(f.catalog.ammoFor(mag.magazineAmmo));

        const Item &scope = f.get("SCOPE");
        QCOMPARE(scope.kind, Kind::Optic);
        QCOMPARE(scope.modifier->zoom, 4.0);
        QCOMPARE(scope.modifier->zeroMax, 500.0);
        QCOMPARE(scope.modifier->zeroStep, 100.0);
        QCOMPARE(f.get("SUPPRESSOR").modifier->damage, 0.9);
        QCOMPARE(f.get("SUPPRESSOR").modifier->recoil, 0.7);
        QCOMPARE(f.get("FRAG").kind, Kind::Throwable);
        QCOMPARE(f.get("FRAG").blast.physical, 100.0);
        QCOMPARE(f.get("FRAG").blastRadius, 5.0);
        QCOMPARE(f.get("MEDPEN").kind, Kind::Consumable);
    }

    void readsArmor()
    {
        const Fixture f;
        const Item &core = f.get("CORE");
        QCOMPARE(core.kind, Kind::Core);
        QCOMPARE(core.armorClass(), QStringLiteral("Light"));
        QCOMPARE(core.storage, 7500.0);
        QCOMPARE(core.armor->resistance.physical, 0.8);
        QCOMPARE(core.armor->resistance.stun, 0.5);
        QCOMPARE(core.armor->resistanceName, QStringLiteral("LightArmor"));
        QCOMPARE(core.armor->protects, QStringList{QStringLiteral("Torso")});
        QCOMPARE(core.armor->tempMin, -50.0);
        const Item &suit = f.get("US");
        QCOMPARE(suit.kind, Kind::Undersuit);
        QCOMPARE(suit.armor->protects.size(), 3);
        QCOMPARE(f.get("PACK").armorClass(), QString());
    }

    void readsBody()
    {
        const Fixture f;
        const Body &b = f.catalog.body;
        QCOMPARE(b.pool, 70.0);
        QCOMPARE(b.parts.size(), std::size_t(4));
        QCOMPARE(b.part(QStringLiteral("Head"))->multiplier, 1.5);
        QCOMPARE(b.part(QStringLiteral("Head"))->nakedMultiplier, 4.0);
        QCOMPARE(b.part(QStringLiteral("Torso"))->health, 20.0);
        QCOMPARE(b.speedFactor(0), 1.0);
        QVERIFY(near(b.speedFactor(5), 0.99));
        QVERIFY(near(b.speedFactor(10), 0.98));
        QVERIFY(near(b.speedFactor(55), 0.79));
        QCOMPARE(b.speedFactor(500), 0.6);
        QVERIFY(b.resistances.contains(QStringLiteral("mediumarmor")));
    }

    void damageFallsOff()
    {
        const Fixture f;
        const Ammo *a = f.catalog.ammoFor(f.get("RIFLE_MAG").magazineAmmo);
        QVERIFY(a);
        QVERIFY(a->gravity);
        QCOMPARE(a->at(0).physical, 10.0);
        QCOMPARE(a->at(50).physical, 10.0);
        QVERIFY(near(a->at(70).physical, 8.0));
        QCOMPARE(a->at(200).physical, 6.0);
        const Ammo *energy = f.catalog.ammoFor(f.get("PISTOL_MAG").magazineAmmo);
        QVERIFY(!energy->gravity);
        QCOMPARE(energy->at(900).energy, 20.0);
    }

    void armorOpensSlots()
    {
        const Fixture f;
        Kit kit(f.catalog);
        QCOMPARE(paths(kit), QStringList{QStringLiteral("undersuit")});
        QVERIFY(!kit.setItem(QStringLiteral("undersuit"), QStringLiteral("CORE")));
        QVERIFY(kit.setItem(QStringLiteral("undersuit"), QStringLiteral("US")));
        QCOMPARE(paths(kit),
                 (QStringList{QStringLiteral("undersuit"), QStringLiteral("helmet"), QStringLiteral("core"),
                              QStringLiteral("arms"), QStringLiteral("legs"), QStringLiteral("wep_stocked_3"),
                              QStringLiteral("wep_sidearm"), QStringLiteral("magazine_attach_1"),
                              QStringLiteral("medPen_attach_1")}));
        QCOMPARE(provider(kit, "wep_stocked_3"), QStringLiteral("undersuit"));
        QCOMPARE(groupOf(*kit.slot(QStringLiteral("core"))), QStringLiteral("armor"));
        QCOMPARE(groupOf(*kit.slot(QStringLiteral("wep_sidearm"))), QStringLiteral("weapons"));
        QCOMPARE(groupOf(*kit.slot(QStringLiteral("magazine_attach_1"))), QStringLiteral("ammo"));
        QCOMPARE(groupOf(*kit.slot(QStringLiteral("medPen_attach_1"))), QStringLiteral("medical"));
        QVERIFY(takesMagazines(*kit.slot(QStringLiteral("magazine_attach_1"))));

        QVERIFY(kit.setItem(QStringLiteral("core"), QStringLiteral("CORE")));
        QCOMPARE(provider(kit, "wep_stocked_3"), QStringLiteral("core"));
        QCOMPARE(provider(kit, "backpack"), QStringLiteral("core"));
        QVERIFY(kit.slot(QStringLiteral("magazine_attach_2")));
        QCOMPARE(groupOf(*kit.slot(QStringLiteral("grenade_attach_1"))), QStringLiteral("throwables"));
        QVERIFY(!kit.slot(QStringLiteral("wep_stocked_2")));

        QVERIFY(!kit.setItem(QStringLiteral("backpack"), QStringLiteral("BIGPACK")));
        QVERIFY(kit.setItem(QStringLiteral("backpack"), QStringLiteral("PACK")));
        QCOMPARE(provider(kit, "wep_stocked_2"), QStringLiteral("backpack"));
        QCOMPARE(provider(kit, "wep_stocked_3"), QStringLiteral("backpack"));
        QVERIFY(kit.setItem(QStringLiteral("wep_stocked_2"), QStringLiteral("RIFLE")));

        // Taking the core off takes the backpack, and the rifle it carried, with it.
        QVERIFY(kit.setItem(QStringLiteral("core"), QString()));
        QVERIFY(!kit.slot(QStringLiteral("backpack")));
        QVERIFY(at(kit, "backpack").isEmpty());
        QVERIFY(at(kit, "wep_stocked_2").isEmpty());
        QCOMPARE(provider(kit, "wep_stocked_3"), QStringLiteral("undersuit"));
    }

    void weaponsTakeAttachments()
    {
        const Fixture f;
        Kit kit = lightKit(f.catalog);
        QVERIFY(!kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("PISTOL")));
        QVERIFY(kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("RIFLE")));
        QCOMPARE(at(kit, "wep_stocked_3/magazine_attach"), QStringLiteral("RIFLE_MAG"));
        QVERIFY(kit.slot(QStringLiteral("wep_stocked_3/optics_attach")));
        QVERIFY(!kit.slot(QStringLiteral("wep_stocked_3/item_grab")));
        QVERIFY(!kit.setItem(QStringLiteral("wep_stocked_3/magazine_attach"), QStringLiteral("PISTOL_MAG")));
        QVERIFY(kit.setItem(QStringLiteral("wep_stocked_3/optics_attach"), QStringLiteral("SCOPE")));
        QVERIFY(kit.setItem(QStringLiteral("wep_stocked_3/barrel_attach"), QStringLiteral("SUPPRESSOR")));

        std::vector<QString> optics;
        for (const Item *i : kit.compatible(QStringLiteral("wep_stocked_3/optics_attach")))
            optics.push_back(i->id);
        std::sort(optics.begin(), optics.end());
        QCOMPARE(optics, (std::vector<QString>{QStringLiteral("SCOPE"), QStringLiteral("SCOPE_GOLD")}));
        std::vector<QString> primaries;
        for (const Item *i : kit.compatible(QStringLiteral("wep_stocked_3")))
            primaries.push_back(i->id);
        QCOMPARE(primaries, (std::vector<QString>{QStringLiteral("BEAMER"), QStringLiteral("RIFLE")}));

        QVERIFY(kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("BEAMER")));
        QVERIFY(at(kit, "wep_stocked_3/optics_attach").isEmpty());
        QCOMPARE(at(kit, "wep_stocked_3/magazine_attach"), QStringLiteral("BEAM_MAG"));

        QVERIFY(kit.setItem(QStringLiteral("wep_sidearm"), QStringLiteral("PISTOL")));
        QCOMPARE(at(kit, "wep_sidearm/magazine_attach"), QStringLiteral("PISTOL_MAG"));
    }

    void skinsAreLeftOut()
    {
        const Fixture f;
        QVERIFY(isSkin(f.get("GILDED")));
        QVERIFY(isSkin(f.get("RUBY")));
        QVERIFY(!isSkin(f.get("RIFLE")));
        QVERIFY(!isSkin(f.get("SCOPE_GOLD")));

        Kit kit = lightKit(f.catalog);
        const auto ids = [&kit](const char *path) {
            std::vector<QString> out;
            for (const Item *i : kit.compatible(QString::fromLatin1(path)))
                out.push_back(i->id);
            std::sort(out.begin(), out.end());
            return out;
        };
        QCOMPARE(ids("wep_stocked_3"),
                 (std::vector<QString>{QStringLiteral("BEAMER"), QStringLiteral("RIFLE")}));
        QCOMPARE(ids("wep_sidearm"), std::vector<QString>{QStringLiteral("PISTOL")});

        // A fitted skin stays listed.
        QVERIFY(kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("GILDED")));
        QCOMPARE(ids("wep_stocked_3"),
                 (std::vector<QString>{QStringLiteral("BEAMER"), QStringLiteral("GILDED"),
                                       QStringLiteral("RIFLE")}));
    }

    void fillsMagazinePouches()
    {
        const Fixture f;
        Kit kit = lightKit(f.catalog);
        QCOMPARE(kit.fillMagazines(), 0);
        kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("RIFLE"));
        kit.setItem(QStringLiteral("magazine_attach_1"), QStringLiteral("RIFLE_MAG"));
        QCOMPARE(kit.fillMagazines(), 1);
        QCOMPARE(at(kit, "magazine_attach_2"), QStringLiteral("RIFLE_MAG"));
    }

    void savesAndRestores()
    {
        const Fixture f;
        Kit kit = lightKit(f.catalog);
        kit.setItem(QStringLiteral("backpack"), QStringLiteral("PACK"));
        kit.setItem(QStringLiteral("wep_stocked_2"), QStringLiteral("RIFLE"));
        kit.setItem(QStringLiteral("wep_stocked_2/magazine_attach"), QString());
        kit.setItem(QStringLiteral("wep_stocked_2/optics_attach"), QStringLiteral("SCOPE"));
        kit.setItem(QStringLiteral("grenade_attach_1"), QStringLiteral("FRAG"));
        const auto saved = kit.entries();

        Kit restored(f.catalog);
        QCOMPARE(restored.apply(saved), 0);
        QCOMPARE(restored.entries(), saved);
        QVERIFY(at(restored, "wep_stocked_2/magazine_attach").isEmpty());

        auto stale = saved;
        stale.append({QStringLiteral("wep_stocked_9"), QStringLiteral("RIFLE")});
        stale.append({QStringLiteral("grenade_attach_1"), QStringLiteral("NO_SUCH_ITEM")});
        Kit partial(f.catalog);
        QCOMPARE(partial.apply(stale), 2);
    }

    void weaponNumbers()
    {
        const Fixture f;
        Kit kit = lightKit(f.catalog);
        kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("RIFLE"));
        kit.setItem(QStringLiteral("wep_stocked_3/optics_attach"), QStringLiteral("SCOPE"));
        kit.setItem(QStringLiteral("wep_stocked_3/barrel_attach"), QStringLiteral("SUPPRESSOR"));
        const auto w = weaponAt(kit, QStringLiteral("wep_stocked_3"));
        QVERIFY(w);
        QCOMPARE(w->capacity, 30);
        QVERIFY(near(w->mass, 3.7));
        QCOMPARE(w->zoom, 4.0);
        QCOMPARE(w->secondZoom, 0.0);
        QVERIFY(near(w->adsTime, 0.3125));
        QCOMPARE(w->zeroMax, 500.0);
        QCOMPARE(w->velocity, 500.0);
        QCOMPARE(w->range, 1000.0);
        QCOMPARE(w->mods.recoil, 0.7);

        const ModeStats &rapid = w->modes[0];
        QVERIFY(near(rapid.alpha(), 9));
        QCOMPARE(rapid.cyclic, 600.0);
        QVERIFY(near(rapid.dps(), 90));
        QVERIFY(near(rapid.spreadMax, 1.5));
        QVERIFY(near(rapid.timeFor(3), 0.2));
        const ModeStats &burst = w->modes[1];
        QVERIFY(near(burst.cyclic, 400));
        QVERIFY(near(burst.timeFor(4), 3 * 60.0 / 900 + 0.25));
        const ModeStats &charge = w->modes[2];
        QVERIFY(near(charge.alpha(), 18));
        QVERIFY(near(charge.cyclic, 40));
        QVERIFY(near(charge.timeFor(1), 1));
        QVERIFY(near(charge.timeFor(2), 2.5));

        QVERIFY(near(w->damageAt(rapid, 70).physical, 7.2));
        QVERIFY(near(w->flightTime(100), 0.2));
        QVERIFY(std::isinf(w->flightTime(1001)));
        QVERIFY(near(w->drop(100, kStandardGravity), 0.5 * kStandardGravity * 0.04));
        QCOMPARE(w->drop(100, 0), 0.0);
        QVERIFY(near(w->holdOver(100, 100, kStandardGravity), 0, 1e-9));
        QVERIFY(near(w->holdOver(200, 100, kStandardGravity), 0.5 * kStandardGravity * 0.04 * 2));
    }

    void stockWeaponMatchesFitted()
    {
        const Fixture f;
        Kit kit = lightKit(f.catalog);
        kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("RIFLE"));
        const auto fitted = weaponAt(kit, QStringLiteral("wep_stocked_3"));
        QVERIFY(fitted);
        QVERIFY(near(fitted->mass, 3.5));

        const Item &rifle = f.get("RIFLE");
        const WeaponStats stock = weaponStats(f.catalog, rifle, &f.get("RIFLE_MAG"));
        QCOMPARE(stock.capacity, 30);
        QCOMPARE(stock.capacity, fitted->capacity);
        QCOMPARE(stock.velocity, fitted->velocity);
        QCOMPARE(stock.mass, 3.0);
        QCOMPARE(stock.modes.size(), fitted->modes.size());
        for (std::size_t i = 0; i < stock.modes.size(); ++i) {
            QVERIFY(near(stock.modes[i].cyclic, fitted->modes[i].cyclic));
            QVERIFY(near(stock.modes[i].dps(), fitted->modes[i].dps()));
        }

        const Item &scope = f.get("SCOPE");
        const WeaponStats scoped =
            weaponStats(f.catalog, rifle, &f.get("RIFLE_MAG"), *scope.modifier, &scope);
        QCOMPARE(scoped.zoom, 4.0);
        QCOMPARE(scoped.zeroMax, 500.0);

        const WeaponStats empty = weaponStats(f.catalog, rifle);
        QVERIFY(!empty.ammo);
        QCOMPARE(empty.capacity, 0);
        QCOMPARE(empty.modes.front().dps(), 0.0);
    }

    void dragSlowsRounds()
    {
        WeaponStats w;
        w.velocity = 100;
        w.drag = 0.5;
        w.gravity = true;
        QVERIFY(near(w.flightTime(100), std::log(2.0) / 0.5));
        QVERIFY(std::isinf(w.flightTime(200)));
        const double t = std::log(2.0) / 0.5;
        QVERIFY(near(w.drop(100, 10), 10 / 0.5 * (t - (1 - std::exp(-0.5 * t)) / 0.5)));
    }

    void beams()
    {
        const Fixture f;
        Kit kit = lightKit(f.catalog);
        kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("BEAMER"));
        const auto w = weaponAt(kit, QStringLiteral("wep_stocked_3"));
        QVERIFY(w);
        const ModeStats &beam = w->modes[0];
        QVERIFY(beam.beam);
        QCOMPARE(beam.dps(), 100.0);
        QCOMPARE(beam.alpha(), 0.0);
        QCOMPARE(w->range, 20.0);
        QCOMPARE(w->damageAt(beam, 10).energy, 100.0);
        QCOMPARE(w->damageAt(beam, 15).energy, 50.0);
        QCOMPARE(w->damageAt(beam, 25).energy, 0.0);
        const auto naked = presetProtection(f.catalog.body, QStringLiteral("none"));
        const Kill k = toDown(beam, w->damageAt(beam, 0), part(naked, "Torso"), 70, w->capacity);
        QVERIFY(k.possible);
        QCOMPARE(k.shots, 0);
        QVERIFY(near(k.seconds, 0.35));
        QVERIFY(!k.reload);
    }

    void protectionAndKills()
    {
        const Fixture f;
        const Kit kit = lightKit(f.catalog);
        const auto mine = protection(kit);
        QVERIFY(near(part(mine, "Torso").armor.physical, 0.95 * 0.8));
        QCOMPARE(part(mine, "Torso").bodyMultiplier, 1.0);
        QCOMPARE(part(mine, "Head").armor.physical, 0.8);
        QVERIFY(near(part(mine, "LeftArm").armor.physical, 0.95));
        QVERIFY(part(mine, "LeftArm").covered);

        const auto none = presetProtection(f.catalog.body, QStringLiteral("none"));
        QVERIFY(!part(none, "Torso").covered);
        QCOMPARE(part(none, "Torso").bodyMultiplier, 2.0);
        const auto medium = presetProtection(f.catalog.body, QStringLiteral("medium"));
        QVERIFY(near(part(medium, "Torso").armor.physical, 0.95 * 0.7));
        QCOMPARE(part(medium, "Head").armor.physical, 0.7);
        // Distortion and stun do not take health.
        QCOMPARE(part(none, "Torso").taken({0, 0, 10, 0, 0, 10}), 0.0);

        Kit armed = lightKit(f.catalog);
        armed.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("RIFLE"));
        const auto w = weaponAt(armed, QStringLiteral("wep_stocked_3"));
        const Kill rapid =
            toDown(w->modes[0], w->damageAt(w->modes[0], 0), part(none, "Torso"), 70, w->capacity);
        QCOMPARE(rapid.shots, 4);
        QVERIFY(near(rapid.seconds, 0.3));
        QVERIFY(!rapid.reload);
        const Kill legs = toDown(w->modes[0], w->damageAt(w->modes[0], 200), part(medium, "LeftLeg"), 70, 10);
        QCOMPARE(legs.shots, int(std::ceil(70 / (6 * 0.95 * 0.7 * 0.8))));
        QVERIFY(legs.reload);
        QVERIFY(!toDown(w->modes[0], {}, part(none, "Torso"), 70, 30).possible);
    }

    void kitTotals()
    {
        const Fixture f;
        Kit kit = lightKit(f.catalog);
        KitTotals t = totals(kit);
        QVERIFY(near(t.mass, 2 + 7.4 + 1.5));
        QVERIFY(near(t.armorMass, t.mass));
        QCOMPARE(t.storage, 7500.0);
        QVERIFY(t.hasTemperature);
        QCOMPARE(t.tempMin, -30.0);
        QCOMPARE(t.tempMax, 60.0);
        QVERIFY(t.exposed.isEmpty());
        QCOMPARE(t.radiation, 3000.0);

        kit.setItem(QStringLiteral("arms"), QStringLiteral("ARMS"));
        kit.setItem(QStringLiteral("legs"), QStringLiteral("LEGS"));
        kit.setItem(QStringLiteral("helmet"), QString());
        kit.setItem(QStringLiteral("wep_stocked_3"), QStringLiteral("RIFLE"));
        kit.setItem(QStringLiteral("magazine_attach_1"), QStringLiteral("RIFLE_MAG"));
        kit.setItem(QStringLiteral("grenade_attach_1"), QStringLiteral("FRAG"));
        kit.setItem(QStringLiteral("medPen_attach_1"), QStringLiteral("MEDPEN"));
        t = totals(kit);
        QCOMPARE(t.tempMin, -50.0);
        QCOMPARE(t.tempMax, 90.0);
        QCOMPARE(t.exposed, QStringList{QStringLiteral("Head")});
        QVERIFY(near(t.weaponMass, 3));
        QVERIFY(near(t.ammoMass, 1.0));
        QVERIFY(near(t.gearMass, 0.5));
        QCOMPARE(t.magazines, 1);
        QCOMPARE(t.throwables, 1);
        QCOMPARE(t.consumables, 1);
    }
};

QTEST_GUILESS_MAIN(TestFps)
#include "tst_fps.moc"
