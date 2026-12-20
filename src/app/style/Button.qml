import QtQuick
import QtQuick.Controls.impl
import QtQuick.Templates as T

// A quiet, outlined button. Pages that need emphasis use AppButton's roles.
T.Button {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 6
    horizontalPadding: 14
    spacing: 6
    hoverEnabled: true
    icon.width: 16
    icon.height: 16
    icon.color: control.palette.buttonText

    contentItem: IconLabel {
        spacing: control.spacing
        mirrored: control.mirrored
        display: control.display
        icon: control.icon
        text: control.text
        font: control.font
        color: control.highlighted || control.checked ? control.palette.accent : control.palette.buttonText
        opacity: control.enabled ? 1 : 0.45
    }

    background: Rectangle {
        implicitWidth: 72
        implicitHeight: 32
        radius: 6
        color: control.down ? control.palette.mid
             : control.hovered ? control.palette.light : control.palette.button
        border.width: 1
        border.color: control.visualFocus || control.checked ? control.palette.accent : control.palette.midlight
        opacity: control.enabled ? 1 : 0.6
        Behavior on color { ColorAnimation { duration: 90 } }
    }
}
