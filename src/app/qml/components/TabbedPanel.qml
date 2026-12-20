pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScApp

// Results in tabs: one tab per entry in `titles`, showing the child at the
// same index (usually a PanelPage).
Item {
    id: panel

    property var titles: []
    property alias currentIndex: bar.currentIndex
    default property alias pages: stack.data

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        TabBar {
            id: bar
            Layout.fillWidth: true
            Repeater {
                model: panel.titles
                delegate: TabButton {
                    required property string modelData
                    text: modelData
                    width: implicitWidth
                }
            }
        }

        StackLayout {
            id: stack
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: bar.currentIndex
        }
    }
}
