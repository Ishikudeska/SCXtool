import QtQuick
import QtQuick.Controls.impl
import QtQuick.Templates as T

T.MenuItem {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    padding: 6
    horizontalPadding: 10
    spacing: 8
    hoverEnabled: true
    icon.width: 16
    icon.height: 16

    contentItem: MenuItemIconLabel {
        readonly property real arrowPadding: control.subMenu && control.arrow ? control.arrow.width + control.spacing : 0
        readonly property real indicatorPadding: control.checkable && control.indicator ? control.indicator.width + control.spacing : 0
        leftPadding: !control.mirrored ? indicatorPadding : arrowPadding
        rightPadding: control.mirrored ? indicatorPadding : arrowPadding
        spacing: control.spacing
        mirrored: control.mirrored
        display: control.display
        alignment: Qt.AlignLeft
        icon: control.icon
        defaultIconColor: control.palette.windowText
        text: control.text
        font: control.font
        color: control.enabled ? control.palette.windowText : control.palette.placeholderText
        menuItem: control
    }

    indicator: Item {
        implicitWidth: 14
        implicitHeight: 14
        x: control.mirrored ? control.width - width - control.rightPadding : control.leftPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        visible: control.checkable
        Rectangle {
            anchors.centerIn: parent
            width: 8
            height: 8
            radius: 4
            color: control.palette.accent
            visible: control.checked
        }
    }

    arrow: Chevron {
        x: control.mirrored ? control.leftPadding : control.width - width - control.rightPadding
        y: control.topPadding + (control.availableHeight - height) / 2
        visible: control.subMenu
        rotation: control.mirrored ? 90 : -90
        color: control.palette.dark
    }

    background: Rectangle {
        implicitWidth: 180
        implicitHeight: 30
        radius: 5
        color: control.down ? control.palette.mid
             : control.highlighted ? control.palette.light : "transparent"
    }
}
