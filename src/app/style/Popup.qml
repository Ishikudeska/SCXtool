pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import QtQuick.Templates as T

T.Popup {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    padding: 12

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 120 }
    }

    background: Rectangle {
        radius: 10
        color: control.palette.window
        border.color: control.palette.mid
        layer.enabled: true
        layer.effect: MultiEffect {
            shadowEnabled: true
            shadowColor: control.palette.shadow
            shadowBlur: 0.8
            shadowVerticalOffset: 6
        }
    }

    T.Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.5)
    }
    T.Overlay.modeless: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.12)
    }
}
