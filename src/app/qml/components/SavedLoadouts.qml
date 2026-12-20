pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

// Saved loadouts behind one button: save the current one under a name, or
// load or delete one saved earlier.
AppButton {
    id: saved

    property var names: []
    property string placeholder
    property string emptyText
    property bool canSave: true

    signal save(string name)
    signal load(string name)
    signal remove(string name)

    text: App.fmt(qsTr("loadout.saved_btn"), { count: names.length })
    onClicked: popup.visible ? popup.close() : popup.open()

    Popup {
        id: popup
        x: saved.width - width
        y: saved.height + 6
        width: 340
        padding: 12
        onOpened: nameField.forceActiveFocus()

        contentItem: ColumnLayout {
            spacing: 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                TextField {
                    id: nameField
                    Layout.fillWidth: true
                    placeholderText: saved.placeholder
                    onAccepted: saveButton.clicked()
                }
                AppButton {
                    id: saveButton
                    role: "apply"
                    text: qsTr("loadout.save_btn")
                    enabled: saved.canSave && nameField.text.trim() !== ""
                    onClicked: {
                        if (!enabled)
                            return
                        saved.save(nameField.text.trim())
                        nameField.clear()
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: Theme.border
            }

            Label {
                visible: saved.names.length === 0
                text: saved.emptyText
                color: Theme.placeholder
            }

            Repeater {
                model: saved.names
                delegate: RowLayout {
                    id: entry
                    required property string modelData
                    Layout.fillWidth: true
                    spacing: 4
                    Label {
                        Layout.fillWidth: true
                        text: entry.modelData
                        color: Theme.text
                        elide: Text.ElideRight
                    }
                    AppButton {
                        role: "load"
                        text: qsTr("loadout.load_saved_btn")
                        onClicked: {
                            saved.load(entry.modelData)
                            popup.close()
                        }
                    }
                    AppButton {
                        role: "ghost"
                        text: qsTr("loadout.delete_saved_btn")
                        onClicked: saved.remove(entry.modelData)
                    }
                }
            }
        }
    }
}
