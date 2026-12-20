import QtQuick
import ScApp

// A small tinted chip for sizes, makers, classes and states.
Rectangle {
    id: pill

    property string text
    property color tint: Theme.dim

    visible: text !== ""
    implicitWidth: label.implicitWidth + 14
    implicitHeight: label.implicitHeight + 5
    radius: height / 2
    color: Theme.alpha(pill.tint, 0.14)

    Text {
        id: label
        anchors.centerIn: parent
        text: pill.text
        color: pill.tint
        font.pixelSize: Theme.smallFont
        font.weight: Font.DemiBold
        font.letterSpacing: 0.2
    }
}
