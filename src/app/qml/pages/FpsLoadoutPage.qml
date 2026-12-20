pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

Item {
    id: page

    property bool active: false
    property string weaponPath: ""
    property int modeIndex: 0
    property real gravity: 1
    property int zero: 0
    property string target: "medium"
    property int range: 25

    // Reading lc.summary makes the report follow every change to the kit.
    readonly property var report: lc.summary && weaponPath !== ""
                                  ? lc.weaponReport(weaponPath, modeIndex, gravity, zero, target, range) : ({})
    readonly property var gravities: [
        { value: 1, label: "1 g" },
        { value: 0.75, label: "0.75 g" },
        { value: 0.5, label: "0.5 g" },
        { value: 0.25, label: "0.25 g" },
        { value: 0, label: qsTr("fps.gravity_none") }
    ]
    readonly property var targets: [
        { key: "none", label: qsTr("fps.target_none") },
        { key: "undersuit", label: qsTr("fps.target_undersuit") },
        { key: "light", label: qsTr("fps.target_light") },
        { key: "medium", label: qsTr("fps.target_medium") },
        { key: "heavy", label: qsTr("fps.target_heavy") },
        { key: "mine", label: qsTr("fps.target_mine") }
    ]

    function syncWeapon() {
        if (lc.weapons.some(w => w.path === weaponPath))
            return
        weaponPath = lc.weapons.length > 0 ? lc.weapons[0].path : ""
        modeIndex = 0
        zero = 0
    }

    FpsLoadoutController {
        id: lc
        active: page.active
        onKitChanged: page.syncWeapon()
    }

    component Cells: RowLayout {
        id: cells
        property var values: []
        property bool header: false
        property color tint: Theme.text
        Layout.fillWidth: true
        spacing: 6
        Repeater {
            model: cells.values
            delegate: Label {
                required property string modelData
                required property int index
                text: modelData
                color: cells.header ? Theme.placeholder : (index === 0 ? Theme.dim : cells.tint)
                font.pixelSize: cells.header ? Theme.smallFont : Theme.fontSize
                font.bold: !cells.header && index > 0
                horizontalAlignment: index === 0 ? Text.AlignLeft : Text.AlignRight
                Layout.fillWidth: index === 0
                Layout.preferredWidth: index === 0 ? 70 : 62
                elide: Text.ElideRight
            }
        }
    }

    component Note: Label {
        Layout.fillWidth: true
        color: Theme.placeholder
        wrapMode: Text.WordWrap
        font.pixelSize: Theme.smallFont
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label { text: qsTr("fps.title"); color: Theme.title; font.pixelSize: 20; font.bold: true }
            Label {
                Layout.fillWidth: true
                text: qsTr("fps.desc")
                color: Theme.dim
                elide: Text.ElideRight
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            visible: lc.status === "nodata" || lc.status === "idle" || (lc.status === "ready" && !lc.hasArmorData)
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.action("restore")
                text: lc.status === "nodata" ? qsTr("fps.no_data")
                    : lc.status === "idle" ? qsTr("fps.not_loaded")
                    : qsTr("fps.no_armor_data")
            }
            AppButton {
                role: "load"
                text: lc.status === "idle" ? qsTr("fps.load_btn") : qsTr("loadout.extract_btn")
                enabled: !App.busy
                onClicked: lc.status === "idle" ? lc.reload() : lc.extractGameData()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            visible: lc.status === "ready"
            AppButton {
                text: qsTr("fps.clear_btn")
                tip: qsTr("fps.clear_tip")
                enabled: !lc.empty
                onClicked: lc.clearKit()
            }
            AppButton {
                text: qsTr("fps.fill_btn")
                tip: qsTr("fps.fill_tip")
                enabled: lc.weapons.length > 0
                onClicked: lc.fillMagazines()
            }
            Item { Layout.fillWidth: true }
            SavedLoadouts {
                names: lc.saved
                placeholder: qsTr("fps.save_placeholder")
                emptyText: qsTr("fps.no_saved")
                canSave: !lc.empty
                onSave: name => lc.saveKit(name)
                onLoad: name => lc.loadKit(name)
                onRemove: name => lc.deleteKit(name)
            }
        }

        Label {
            visible: lc.status === "loading"
            text: qsTr("fps.loading")
            color: Theme.placeholder
        }

        StatStrip {
            visible: lc.status === "ready"
            Stat { emphasis: true; value: lc.summary.carried ?? ""; caption: qsTr("fps.carried") }
            Stat { value: lc.summary.speed ?? ""; caption: qsTr("fps.speed") }
            Stat { value: lc.summary.armorClass ?? ""; caption: qsTr("fps.armor_class") }
            Stat { value: lc.summary.storage ?? ""; caption: qsTr("fps.storage") }
            Stat {
                value: page.report.dps ?? ""
                caption: App.fmt(qsTr("fps.weapon_dps"),
                                 { weapon: lc.weapons.find(w => w.path === page.weaponPath)?.name ?? "" })
            }
        }

        RowLayout {
            id: main
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16
            visible: lc.status === "ready"

            ScrollView {
                id: gearScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                SlotList {
                    width: gearScroll.availableWidth - 4
                    sections: lc.sections
                    headline: ["fps.stat_dps", "fps.stat_damage_taken", "fps.stat_rounds", "fps.stat_zoom",
                               "fps.stat_blast", "fps.stat_storage", "fps.stat_recoil", "fps.stat_spread",
                               "fps.stat_damage", "fps.stat_fire_rate", "fps.stat_velocity", "fps.stat_noise"]
                    extra: "fps.stat_mass"
                    onPick: (path, label) => picker.openFor(path, label)
                }
            }

            TabbedPanel {
                Layout.preferredWidth: Math.max(420, Math.min(560, main.width * 0.4))
                Layout.fillHeight: true
                titles: [qsTr("fps.firepower"), qsTr("fps.protection"), qsTr("fps.tab_weight")]

                PanelPage {
                    Card {
                        Label {
                            visible: lc.weapons.length === 0
                            text: qsTr("fps.no_weapons")
                            color: Theme.placeholder
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            visible: lc.weapons.length > 0
                            ComboBox {
                                id: weaponBox
                                Layout.fillWidth: true
                                model: lc.weapons
                                textRole: "name"
                                currentIndex: lc.weapons.findIndex(w => w.path === page.weaponPath)
                                onActivated: index => {
                                    page.weaponPath = lc.weapons[index].path
                                    page.modeIndex = 0
                                    page.zero = 0
                                }
                            }
                            ComboBox {
                                id: modeBox
                                Layout.preferredWidth: 120
                                model: page.report.modes ?? []
                                textRole: "name"
                                visible: count > 1
                                currentIndex: page.modeIndex
                                onActivated: index => page.modeIndex = index
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            visible: lc.weapons.length > 0
                            Stat { value: page.report.alpha ?? ""; caption: qsTr("fps.alpha") }
                            Stat { emphasis: true; value: page.report.dps ?? ""; caption: qsTr("fps.dps") }
                            Stat { value: page.report.rpm ?? ""; caption: qsTr("fps.rpm") }
                        }
                        Repeater {
                            model: page.report.rows ?? []
                            delegate: KeyValue {
                                required property var modelData
                                label: modelData.label
                                value: modelData.value
                            }
                        }
                        Note { text: page.report.note ?? ""; visible: text !== "" }
                }

                Card {
                    title: qsTr("fps.ballistics")
                    visible: (page.report.table ?? []).length > 0
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        visible: !(page.report.beam ?? false)
                        Label { text: qsTr("fps.gravity"); color: Theme.dim }
                        ComboBox {
                            Layout.preferredWidth: 110
                            model: page.gravities
                            textRole: "label"
                            currentIndex: page.gravities.findIndex(g => g.value === page.gravity)
                            onActivated: index => page.gravity = page.gravities[index].value
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: qsTr("fps.zero")
                            color: Theme.dim
                            visible: zeroBox.visible
                        }
                        SpinBox {
                            id: zeroBox
                            visible: (page.report.zeroMax ?? 0) > 0 && (page.report.drops ?? false)
                            from: 0
                            to: page.report.zeroMax ?? 0
                            stepSize: Math.max(1, page.report.zeroStep ?? 100)
                            value: page.zero
                            onValueModified: page.zero = value
                            textFromValue: (v) => v === 0 ? qsTr("fps.zero_off") : v + " m"
                            valueFromText: (t) => parseInt(t) || 0
                            Layout.preferredWidth: 120
                        }
                    }
                    Cells {
                        header: true
                        values: page.report.beam ?? false
                            ? [qsTr("fps.col_range"), qsTr("fps.col_dps"), "", "", qsTr("fps.col_time_down")]
                            : [qsTr("fps.col_range"), qsTr("fps.col_damage"), qsTr("fps.col_aim"),
                               qsTr("fps.col_flight"), qsTr("fps.col_shots")]
                    }
                    Repeater {
                        model: page.report.table ?? []
                        delegate: Cells {
                            required property var modelData
                            values: page.report.beam ?? false
                                ? [modelData.distance, modelData.damage, "", "", modelData.shots]
                                : [modelData.distance, modelData.damage, modelData.aim, modelData.time, modelData.shots]
                        }
                    }
                    Note {
                        text: (page.report.beam ?? false) ? qsTr("fps.beam_note")
                            : (page.report.drops ?? false) ? qsTr("fps.ballistics_note")
                            : qsTr("fps.no_drop_note")
                    }
                }

                Card {
                    title: qsTr("fps.time_to_down")
                    visible: lc.hasArmorData && (page.report.kills ?? []).length > 0
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label { text: qsTr("fps.target"); color: Theme.dim }
                        ComboBox {
                            Layout.fillWidth: true
                            model: page.targets
                            textRole: "label"
                            currentIndex: page.targets.findIndex(t => t.key === page.target)
                            onActivated: index => page.target = page.targets[index].key
                        }
                        Label { text: qsTr("fps.at_range"); color: Theme.dim }
                        SpinBox {
                            from: 0
                            to: 3000
                            stepSize: 5
                            editable: true
                            value: page.range
                            onValueModified: page.range = value
                            Layout.preferredWidth: 100
                        }
                        Label { text: "m"; color: Theme.dim }
                    }
                    Label {
                        visible: page.report.outOfRange ?? false
                        text: qsTr("fps.out_of_range")
                        color: Theme.action("needsApply")
                    }
                    Cells {
                        header: true
                        values: [qsTr("fps.col_part"), qsTr("fps.col_shots"), qsTr("fps.col_time"), ""]
                    }
                    Repeater {
                        model: page.report.kills ?? []
                        delegate: Cells {
                            required property var modelData
                            values: [modelData.label, modelData.shots, modelData.time,
                                     modelData.reload ? qsTr("fps.reload") : ""]
                            tint: modelData.reload ? Theme.action("needsApply") : Theme.text
                        }
                    }
                    Note { text: qsTr("fps.ttk_note") }
                }
                }
                PanelPage {
                    Card {
                        visible: lc.hasArmorData
                        Cells {
                            header: true
                            values: [qsTr("fps.col_part"), qsTr("fps.col_armor"), qsTr("fps.col_body"), qsTr("fps.col_ehp")]
                        }
                        Repeater {
                            model: lc.summary.protection ?? []
                            delegate: Cells {
                                required property var modelData
                                values: [modelData.label, modelData.armor, modelData.multiplier, modelData.ehp]
                                tint: modelData.covered ? Theme.text : Theme.action("needsApply")
                            }
                        }
                        KeyValue { label: qsTr("fps.temperature"); value: lc.summary.temperature ?? "" }
                        KeyValue {
                            label: qsTr("fps.exposed")
                            value: lc.summary.exposed ?? ""
                            valueColor: Theme.action("needsApply")
                        }
                        KeyValue { label: qsTr("fps.radiation"); value: lc.summary.radiation ?? "" }
                        Note { text: App.fmt(qsTr("fps.protection_note"), { pool: lc.summary.pool ?? "" }) }
                }
                }
                PanelPage {
                    Card {
                        Repeater {
                            model: lc.summary.breakdown ?? []
                            delegate: KeyValue {
                                required property var modelData
                                label: modelData.label
                                value: modelData.value
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Label { text: qsTr("fps.cargo_label"); color: Theme.dim; Layout.fillWidth: true }
                            SpinBox {
                                id: cargoBox
                                from: 0
                                to: 500
                                editable: true
                                value: Math.round(lc.cargo)
                                onValueModified: lc.cargo = value
                                Layout.preferredWidth: 110
                            }
                            Label { text: "kg"; color: Theme.dim }
                        }
                        KeyValue { label: qsTr("fps.carrying"); value: lc.summary.carry ?? "" }
                        Note { text: qsTr("fps.weight_note") }
                }
                }
            }
        }
    }

    ItemPicker {
        id: picker
        controller: lc
        emptyText: qsTr("fps.empty_slot")
        matchText: qsTr("fps.fits_weapon")
    }
}
