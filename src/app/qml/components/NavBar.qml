pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import ScApp

// Text tabs on the window's own background: quiet until hovered, and the
// current one bright with an accent underline.
Rectangle {
    id: nav

    property var pages: []
    property string current: ""
    signal selected(string id)

    implicitHeight: 40
    color: Theme.window

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.border
    }

    Flickable {
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        contentWidth: tabs.width
        flickableDirection: Flickable.HorizontalFlick
        boundsBehavior: Flickable.StopAtBounds
        clip: true

        Row {
            id: tabs
            height: parent.height
            spacing: 2

            Repeater {
                model: nav.pages
                delegate: AbstractButton {
                    id: tab
                    required property var modelData
                    readonly property bool active: nav.current === modelData.id
                    objectName: "nav_" + modelData.id
                    height: tabs.height
                    width: label.implicitWidth + 26
                    hoverEnabled: true
                    onClicked: nav.selected(modelData.id)

                    contentItem: Label {
                        id: label
                        text: tab.modelData.title
                        color: tab.active ? Theme.title : tab.hovered ? Theme.text : Theme.dim
                        font.pixelSize: Theme.fontSize
                        font.weight: tab.active ? Font.DemiBold : Font.Normal
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        Behavior on color { ColorAnimation { duration: 100 } }
                    }
                    background: Item {
                        Rectangle {
                            anchors.fill: parent
                            anchors.topMargin: 5
                            anchors.bottomMargin: 7
                            radius: Theme.radius
                            color: Theme.raised
                            opacity: tab.hovered && !tab.active ? 1 : 0
                            Behavior on opacity { NumberAnimation { duration: 100 } }
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.bottom: parent.bottom
                            width: tab.active ? parent.width - 18 : 0
                            height: 2
                            radius: 1
                            color: Theme.accent
                            Behavior on width { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                        }
                    }
                }
            }
        }
    }
}
