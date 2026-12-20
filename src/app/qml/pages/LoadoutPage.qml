pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

Item {
    id: page

    property bool active: false
    property string shipSearch: ""
    property string versusId: ""
    readonly property var shownShips: {
        const q = shipSearch.trim().toLowerCase()
        return q === "" ? lc.ships
                        : lc.ships.filter(s => (s.name + " " + s.manufacturer + " " + s.role).toLowerCase().includes(q))
    }

    LoadoutController {
        id: lc
        active: page.active
    }

    component TypeRow: RowLayout {
        id: typeRow
        property string label
        property var values: ({})
        Layout.fillWidth: true
        spacing: 8
        Label { text: typeRow.label; color: Theme.dim; Layout.fillWidth: true; elide: Text.ElideRight }
        Repeater {
            model: ["physical", "energy", "distortion"]
            delegate: Label {
                required property string modelData
                text: typeRow.values[modelData] ?? ""
                color: Theme.text
                horizontalAlignment: Text.AlignRight
                Layout.preferredWidth: 58
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.spacing
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label { text: qsTr("loadout.title"); color: Theme.title; font.pixelSize: 20; font.bold: true }
            Label {
                Layout.fillWidth: true
                text: qsTr("loadout.desc")
                color: Theme.dim
                elide: Text.ElideRight
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            visible: lc.status === "nodata" || lc.status === "idle" || (lc.status === "ready" && !lc.hasVehicles)
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.action("restore")
                text: lc.status === "nodata" ? qsTr("loadout.no_data")
                    : lc.status === "idle" ? qsTr("loadout.not_loaded")
                    : qsTr("loadout.no_vehicles")
            }
            AppButton {
                role: "load"
                text: lc.status === "idle" ? qsTr("loadout.load_btn") : qsTr("loadout.extract_btn")
                enabled: !App.busy
                onClicked: lc.status === "idle" ? lc.reload() : lc.extractGameData()
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            visible: lc.ships.length > 0
            TextField {
                id: shipSearchField
                Layout.preferredWidth: 180
                placeholderText: qsTr("loadout.search_placeholder")
                onTextEdited: page.shipSearch = text
            }
            ComboBox {
                id: shipBox
                objectName: "loadoutShip"
                Layout.preferredWidth: 300
                model: page.shownShips
                textRole: "name"
                currentIndex: page.shownShips.findIndex(s => s.id === lc.shipId)
                displayText: lc.ship.name ?? ""
                onActivated: index => lc.shipId = page.shownShips[index].id
            }
            AppButton {
                text: qsTr("loadout.reset_btn")
                enabled: lc.modified
                tip: qsTr("loadout.reset_tip")
                onClicked: lc.resetLoadout()
            }
            Pill {
                text: lc.modified ? qsTr("loadout.modified") : ""
                tint: Theme.action("restore")
            }
            Item { Layout.fillWidth: true }
            SavedLoadouts {
                names: lc.saved
                placeholder: qsTr("loadout.save_placeholder")
                emptyText: qsTr("loadout.no_saved")
                canSave: lc.shipId !== ""
                onSave: name => lc.saveLoadout(name)
                onLoad: name => lc.loadLoadout(name)
                onRemove: name => lc.deleteLoadout(name)
            }
        }

        Label {
            visible: lc.status === "loading"
            text: qsTr("loadout.loading")
            color: Theme.placeholder
        }

        StatStrip {
            visible: lc.shipId !== ""
            Stat { emphasis: true; value: lc.totals.damage?.sustained ?? ""; caption: qsTr("loadout.sustained_dps") }
            Stat { value: lc.totals.damage?.burst ?? ""; caption: qsTr("loadout.burst_dps") }
            Stat { value: lc.totals.defense?.shieldHp ?? ""; caption: qsTr("loadout.shield_hp") }
            Stat { value: lc.ship.hullHp ?? ""; caption: qsTr("loadout.hull_hp") }
            Stat { value: lc.totals.flight?.scm ?? ""; caption: qsTr("loadout.scm_speed") }
            Stat {
                value: lc.totals.power ? (lc.totals.power.used ?? 0) + " / " + (lc.totals.power.output ?? "") : ""
                valueColor: (lc.totals.power?.over ?? false) ? Theme.action("needsApply") : Theme.title
                caption: qsTr("loadout.pips_used")
            }
        }

        RowLayout {
            id: main
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16
            visible: lc.shipId !== ""

            ScrollView {
                id: gearScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth

                SlotList {
                    width: gearScroll.availableWidth - 4
                    sections: lc.sections
                    headline: ["loadout.stat_sustained", "loadout.stat_damage", "loadout.stat_shield_hp",
                               "loadout.stat_power_output", "loadout.stat_coolant", "loadout.stat_speed",
                               "loadout.stat_decoys", "loadout.stat_noise"]
                    onPick: (path, label) => picker.openFor(path, label)
                }
            }

            TabbedPanel {
                Layout.preferredWidth: Math.max(420, Math.min(560, main.width * 0.4))
                Layout.fillHeight: true
                titles: [qsTr("loadout.damage"), qsTr("loadout.defense"), qsTr("loadout.power"),
                         qsTr("loadout.flight"), qsTr("loadout.tab_ship")]

                PanelPage {
                    Card {
                        RowLayout {
                            Layout.fillWidth: true
                            Stat { value: lc.totals.damage?.alpha ?? ""; caption: qsTr("loadout.alpha") }
                            Stat { emphasis: true; value: lc.totals.damage?.sustained ?? ""; caption: qsTr("loadout.sustained_dps") }
                            Stat { value: lc.totals.damage?.burst ?? ""; caption: qsTr("loadout.burst_dps") }
                        }
                        Repeater {
                            model: lc.totals.damage?.groups ?? []
                            delegate: KeyValue {
                                required property var modelData
                                label: App.fmt(qsTr("loadout.group_line"), { group: modelData.label, guns: modelData.guns })
                                value: modelData.alpha + "  ·  " + modelData.sustained + "  ·  " + modelData.burst
                            }
                        }
                        KeyValue { label: qsTr("loadout.missiles"); value: lc.totals.damage?.missiles ?? "" }
                        KeyValue { label: qsTr("loadout.bombs"); value: lc.totals.damage?.bombs ?? "" }
                        TypeRow {
                            label: ""
                            values: ({ physical: qsTr("loadout.type_physical"), energy: qsTr("loadout.type_energy"),
                                       distortion: qsTr("loadout.type_distortion") })
                        }
                        TypeRow {
                            label: qsTr("loadout.burst_by_type")
                            values: lc.totals.damage ?? ({})
                        }
                    }

                    Card {
                        title: qsTr("loadout.simulations")
                        RowLayout {
                            Layout.fillWidth: true
                            visible: (lc.totals.quantum?.speed ?? "") !== ""
                            spacing: 6
                            Label { text: qsTr("loadout.travel_label"); color: Theme.dim }
                            SpinBox {
                                id: distance
                                from: 1
                                to: 100000
                                value: 20
                                editable: true
                                Layout.preferredWidth: 110
                            }
                            Label { text: "Gm"; color: Theme.dim }
                            Item { Layout.fillWidth: true }
                            Label {
                                text: lc.totals.quantum ? lc.travelTime(distance.value) : ""
                                color: Theme.text
                                font.bold: true
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Label { text: qsTr("loadout.versus_label"); color: Theme.dim }
                            ComboBox {
                                id: targetBox
                                Layout.fillWidth: true
                                model: lc.ships
                                textRole: "name"
                                currentIndex: lc.ships.findIndex(s => s.id === page.versusId)
                                displayText: currentIndex < 0 ? qsTr("loadout.versus_pick") : currentText
                                onActivated: index => page.versusId = lc.ships[index].id
                            }
                        }
                        Item {
                            id: fight
                            Layout.fillWidth: true
                            implicitHeight: fightRows.implicitHeight
                            visible: page.versusId !== ""
                            readonly property var result: lc.totals && page.versusId !== "" ? lc.engage(page.versusId)
                                                                                           : ({})
                            ColumnLayout {
                                id: fightRows
                                width: parent.width
                                spacing: 4
                                KeyValue { label: qsTr("loadout.versus_shields"); value: fight.result.shieldTime ?? "" }
                                KeyValue { label: qsTr("loadout.versus_kill"); value: fight.result.killTime ?? "" }
                                KeyValue {
                                    label: qsTr("loadout.versus_deflected")
                                    value: (fight.result.deflected ?? 0) > 0 ? String(fight.result.deflected) : ""
                                    valueColor: Theme.action("needsApply")
                                }
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("loadout.simulation_note")
                            color: Theme.placeholder
                            wrapMode: Text.WordWrap
                            font.pixelSize: Theme.smallFont
                        }
                    }
                }
                PanelPage {
                    Card {
                        RowLayout {
                            Layout.fillWidth: true
                            Stat { emphasis: true; value: lc.totals.defense?.shieldHp ?? ""; caption: qsTr("loadout.shield_hp") }
                            Stat { value: lc.totals.defense?.shieldRegen ?? ""; caption: qsTr("loadout.shield_regen") }
                            Stat { value: lc.totals.defense?.armorHp ?? ""; caption: qsTr("loadout.armor_hp") }
                        }
                        TypeRow {
                            label: ""
                            values: ({ physical: qsTr("loadout.type_physical"), energy: qsTr("loadout.type_energy"),
                                       distortion: qsTr("loadout.type_distortion") })
                        }
                        TypeRow { label: qsTr("loadout.shield_resistance"); values: lc.totals.defense?.resistance ?? ({}) }
                        TypeRow { label: qsTr("loadout.shield_absorption"); values: lc.totals.defense?.absorption ?? ({}) }
                        TypeRow { label: qsTr("loadout.armor_deflection"); values: lc.totals.defense?.deflection ?? ({}) }
                        TypeRow { label: qsTr("loadout.armor_reduction"); values: lc.totals.defense?.reduction ?? ({}) }
                        KeyValue {
                            label: qsTr("loadout.signatures")
                            value: lc.totals.defense ? "EM " + lc.totals.defense.em + "  ·  IR " + lc.totals.defense.ir
                                                       + "  ·  CS " + lc.totals.defense.cs : ""
                        }
                        KeyValue {
                            label: qsTr("loadout.countermeasures")
                            value: lc.totals.defense ? App.fmt(qsTr("loadout.countermeasures_value"),
                                                               { decoys: lc.totals.defense.decoys,
                                                                 noise: lc.totals.defense.noise }) : ""
                        }
                    }
                }
                PanelPage {
                    Card {
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            AppButton {
                                text: qsTr("loadout.scm")
                                checkable: true
                                checked: !lc.nav
                                onClicked: lc.nav = false
                            }
                            AppButton {
                                text: qsTr("loadout.nav")
                                checkable: true
                                checked: lc.nav
                                onClicked: lc.nav = true
                            }
                            Item { Layout.fillWidth: true }
                            AppButton {
                                text: qsTr("loadout.auto_power")
                                tip: qsTr("loadout.auto_power_tip")
                                onClicked: lc.resetPower()
                            }
                        }
                        KeyValue {
                            label: qsTr("loadout.pips_used")
                            value: (lc.totals.power?.used ?? 0) + " / " + (lc.totals.power?.output ?? "")
                            valueColor: (lc.totals.power?.over ?? false) ? Theme.action("needsApply") : Theme.text
                        }
                        Repeater {
                            model: lc.power
                            delegate: RowLayout {
                                id: consumer
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 6
                                ColumnLayout {
                                    Layout.preferredWidth: 130
                                    spacing: 0
                                    Label {
                                        Layout.fillWidth: true
                                        text: consumer.modelData.label
                                        color: Theme.text
                                        elide: Text.ElideRight
                                        font.pixelSize: Theme.smallFont + 1
                                    }
                                    Label {
                                        text: consumer.modelData.categoryLabel
                                        color: Theme.placeholder
                                        font.pixelSize: Theme.smallFont
                                    }
                                }
                                Flow {
                                    Layout.fillWidth: true
                                    spacing: 3
                                    Repeater {
                                        model: consumer.modelData.max
                                        delegate: Rectangle {
                                            id: pip
                                            required property int index
                                            readonly property bool on: index < consumer.modelData.pips
                                            width: 16
                                            height: 16
                                            radius: 3
                                            color: on ? Theme.chunk : "transparent"
                                            border.color: index < consumer.modelData.min ? Theme.highlight : Theme.groove
                                            MouseArea {
                                                anchors.fill: parent
                                                onClicked: lc.setPips(consumer.modelData.key,
                                                                      pip.index === 0 && consumer.modelData.pips === 1
                                                                          ? 0 : pip.index + 1)
                                            }
                                        }
                                    }
                                }
                                Label {
                                    text: consumer.modelData.pips + "/" + consumer.modelData.max
                                    color: Theme.dim
                                    font.pixelSize: Theme.smallFont
                                }
                            }
                        }
                        KeyValue { label: qsTr("loadout.coolant"); value: lc.totals.power?.coolant ?? "" }
                        KeyValue { label: qsTr("loadout.weapon_power"); value: lc.totals.damage?.efficiency ?? "" }
                        KeyValue {
                            label: qsTr("loadout.signature_estimate")
                            value: lc.totals.power ? "EM " + lc.totals.power.em + "  ·  IR " + lc.totals.power.ir : ""
                        }
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("loadout.power_note")
                            color: Theme.placeholder
                            wrapMode: Text.WordWrap
                            font.pixelSize: Theme.smallFont
                        }
                    }
                }
                PanelPage {
                    Card {
                        KeyValue { label: qsTr("loadout.scm_speed"); value: lc.totals.flight?.scm ?? "" }
                        KeyValue { label: qsTr("loadout.boost_speed"); value: lc.totals.flight?.boost ?? "" }
                        KeyValue { label: qsTr("loadout.max_speed"); value: lc.totals.flight?.max ?? "" }
                        KeyValue { label: qsTr("loadout.pitch"); value: lc.totals.flight?.pitch ?? "" }
                        KeyValue { label: qsTr("loadout.yaw"); value: lc.totals.flight?.yaw ?? "" }
                        KeyValue { label: qsTr("loadout.roll"); value: lc.totals.flight?.roll ?? "" }
                        KeyValue { label: qsTr("loadout.boost_tank_label"); value: lc.totals.flight?.boostTank ?? "" }
                        KeyValue { label: qsTr("loadout.main_thrust"); value: lc.totals.flight?.mainThrust ?? "" }
                        KeyValue { label: qsTr("loadout.retro_thrust"); value: lc.totals.flight?.retroThrust ?? "" }
                        KeyValue { label: qsTr("loadout.maneuver_thrust"); value: lc.totals.flight?.maneuverThrust ?? "" }
                        KeyValue { label: qsTr("loadout.acceleration"); value: lc.totals.flight?.accel ?? "" }
                        KeyValue { label: qsTr("loadout.hydrogen"); value: lc.totals.flight?.fuel ?? "" }
                        KeyValue { label: qsTr("loadout.quantum_fuel"); value: lc.totals.flight?.quantumFuel ?? "" }
                    }

                    Card {
                        title: qsTr("loadout.quantum")
                        visible: (lc.totals.quantum?.speed ?? "") !== ""
                        KeyValue { label: qsTr("loadout.qt_speed"); value: lc.totals.quantum?.speed ?? "" }
                        KeyValue { label: qsTr("loadout.qt_spline"); value: lc.totals.quantum?.spline ?? "" }
                        KeyValue { label: qsTr("loadout.qt_spool"); value: lc.totals.quantum?.spool ?? "" }
                        KeyValue { label: qsTr("loadout.qt_cooldown"); value: lc.totals.quantum?.cooldown ?? "" }
                        KeyValue { label: qsTr("loadout.qt_accel"); value: lc.totals.quantum?.accel ?? "" }
                        KeyValue { label: qsTr("loadout.qt_fuel"); value: lc.totals.quantum?.fuel ?? "" }
                        KeyValue { label: qsTr("loadout.qt_range"); value: lc.totals.quantum?.range ?? "" }
                    }
                }
                PanelPage {
                    Card {
                        title: lc.ship.name ?? ""
                        Label {
                            text: lc.ship.manufacturer ?? ""
                            color: Theme.dim
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 4
                            Pill { text: lc.ship.size ?? ""; tint: Theme.em4 }
                            Pill { text: lc.ship.career ?? ""; tint: Theme.em4 }
                            Pill { text: lc.ship.role ?? ""; tint: Theme.em4 }
                            Pill { text: lc.ship.crew ?? ""; tint: Theme.em4 }
                            Pill { text: (lc.ship.ground ?? false) ? qsTr("loadout.ground") : ""; tint: Theme.em4 }
                        }
                        KeyValue { label: qsTr("loadout.dimensions"); value: lc.ship.dimensions ?? "" }
                        KeyValue { label: qsTr("loadout.hull_mass"); value: lc.ship.mass ?? "" }
                        KeyValue { label: qsTr("loadout.loaded_mass"); value: lc.ship.loadedMass ?? "" }
                        KeyValue { label: qsTr("loadout.hull_hp"); value: lc.ship.hullHp ?? "" }
                        KeyValue {
                            label: App.fmt(qsTr("loadout.vital_hp"), { count: lc.ship.vitalParts ?? 0 })
                            value: lc.ship.vitalHp ?? ""
                        }
                        Label {
                            Layout.fillWidth: true
                            visible: text !== ""
                            text: lc.ship.description ?? ""
                            color: Theme.text
                            wrapMode: Text.WordWrap
                            font.pixelSize: Theme.smallFont + 1
                            topPadding: 4
                        }
                    }
                }
            }
        }
    }

    ItemPicker {
        id: picker
        controller: lc
    }
}
