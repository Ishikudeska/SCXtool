import QtQuick
import QtQuick.Controls.impl
import QtQuick.Templates as T

// Text tabs: quiet until chosen, then bright with an accent underline.
T.TabButton {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 8
    horizontalPadding: 14
    spacing: 6
    hoverEnabled: true
    icon.width: 16
    icon.height: 16

    contentItem: IconLabel {
        spacing: control.spacing
        mirrored: control.mirrored
        display: control.display
        icon: control.icon
        text: control.text
        font.family: control.font.family
        font.pixelSize: control.font.pixelSize
        font.weight: control.checked ? Font.DemiBold : Font.Normal
        color: control.checked ? control.palette.windowText
             : control.hovered ? control.palette.windowText : control.palette.dark
    }

    background: Item {
        implicitHeight: 36
        Rectangle {
            anchors.fill: parent
            anchors.bottomMargin: 2
            radius: 6
            visible: control.hovered && !control.checked
            color: control.palette.light
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            width: parent.width - 16
            height: 2
            radius: 1
            visible: control.checked
            color: control.palette.accent
        }
    }
}
