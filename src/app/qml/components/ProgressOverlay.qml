import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

Popup {
    id: overlay

    readonly property var task: App.tasks
    anchors.centerIn: Overlay.overlay
    width: Math.min(520, parent ? parent.width - 40 : 520)
    modal: true
    closePolicy: Popup.NoAutoClose
    visible: task.running
    padding: 22

    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }

    background: Rectangle {
        color: Theme.panel
        border.color: Theme.borderStrong
        radius: Theme.radiusLarge
    }

    contentItem: ColumnLayout {
        spacing: 12

        Label {
            text: overlay.task.title
            color: Theme.title
            font.pixelSize: Theme.headingFont + 1
            font.weight: Font.DemiBold
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }
        Label {
            text: overlay.task.message
            color: Theme.dim
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            visible: text !== ""
        }
        ProgressBar {
            id: bar
            Layout.fillWidth: true
            from: 0
            to: Math.max(1, overlay.task.total)
            value: overlay.task.completed
            indeterminate: overlay.task.total <= 0
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: overlay.task.total > 0 ? overlay.task.completed + " / " + overlay.task.total : ""
                color: Theme.placeholder
                font.pixelSize: Theme.smallFont
                Layout.fillWidth: true
            }
            AppButton {
                text: overlay.task.cancelRequested ? qsTr("scx.cancelling") : qsTr("scx.cancel")
                visible: overlay.task.cancellable
                enabled: !overlay.task.cancelRequested
                onClicked: overlay.task.cancel()
            }
        }
    }
}
