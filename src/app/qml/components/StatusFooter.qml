import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

Rectangle {
    implicitHeight: 28
    color: Theme.window

    Rectangle {
        anchors.top: parent.top
        width: parent.width
        height: 1
        color: Theme.border
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 16

        Label {
            text: App.statusText
            color: Theme.dim
            elide: Text.ElideRight
            Layout.fillWidth: true
            font.pixelSize: Theme.smallFont
        }
        Label {
            visible: App.loaded
            text: App.fmt(qsTr("scx.footer_counts"), {
                total: App.strings.totalCount.toLocaleString(Qt.locale("en_US"), "f", 0),
                modified: App.strings.modifiedCount.toLocaleString(Qt.locale("en_US"), "f", 0),
                enhanced: App.strings.enhancedCount.toLocaleString(Qt.locale("en_US"), "f", 0)
            })
            color: Theme.placeholder
            font.pixelSize: Theme.smallFont
        }
        Row {
            spacing: 6
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 6
                height: 6
                radius: 3
                color: Theme.accent
            }
            Label {
                text: App.fmt(qsTr("status_bar.channel_indicator"), { channel: App.channel })
                color: Theme.accent
                font.pixelSize: Theme.smallFont
                font.weight: Font.DemiBold
            }
        }
        Label {
            text: "v" + App.version
            color: Theme.placeholder
            font.pixelSize: Theme.smallFont
        }
    }
}
