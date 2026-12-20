import QtQuick
import QtQuick.Controls.impl
import QtQuick.Controls.Basic.impl
import QtQuick.Templates as T

// A slim field with quiet − and + buttons inside its edges.
T.SpinBox {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            contentItem.implicitWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             up.implicitIndicatorHeight, down.implicitIndicatorHeight)

    hoverEnabled: true
    leftPadding: padding + (control.mirrored ? (up.indicator ? up.indicator.width : 0)
                                             : (down.indicator ? down.indicator.width : 0))
    rightPadding: padding + (control.mirrored ? (down.indicator ? down.indicator.width : 0)
                                              : (up.indicator ? up.indicator.width : 0))

    validator: IntValidator {
        locale: control.locale.name
        bottom: Math.min(control.from, control.to)
        top: Math.max(control.from, control.to)
    }

    contentItem: TextInput {
        z: 2
        text: control.displayText
        clip: width < implicitWidth
        padding: 4
        font: control.font
        color: control.palette.text
        selectionColor: control.palette.highlight
        selectedTextColor: control.palette.highlightedText
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !control.editable
        validator: control.validator
        inputMethodHints: control.inputMethodHints
        opacity: control.enabled ? 1 : 0.5
        T.ContextMenu.menu: TextEditingContextMenu {
            editor: parent
        }
    }

    component Step: Rectangle {
        id: step
        required property T.SpinBox spin
        property bool plus: false
        property bool pressed: false
        property bool hovered: false
        implicitWidth: 28
        implicitHeight: 32
        height: step.spin.height - 6
        y: 3
        radius: 4
        color: pressed ? step.spin.palette.mid : hovered ? step.spin.palette.light : "transparent"
        readonly property color ink: enabled ? (hovered ? step.spin.palette.accent : step.spin.palette.dark)
                                             : step.spin.palette.midlight
        Rectangle {
            anchors.centerIn: parent
            width: 9
            height: 1.6
            radius: 1
            color: step.ink
        }
        Rectangle {
            anchors.centerIn: parent
            visible: step.plus
            width: 1.6
            height: 9
            radius: 1
            color: step.ink
        }
    }

    up.indicator: Step {
        spin: control
        x: control.mirrored ? 3 : control.width - width - 3
        plus: true
        pressed: control.up.pressed
        hovered: control.up.hovered
        enabled: control.value < control.to
    }

    down.indicator: Step {
        spin: control
        x: control.mirrored ? control.width - width - 3 : 3
        pressed: control.down.pressed
        hovered: control.down.hovered
        enabled: control.value > control.from
    }

    background: Rectangle {
        implicitWidth: 120
        implicitHeight: 32
        radius: 6
        color: control.palette.base
        opacity: control.enabled ? 1 : 0.6
        border.width: control.activeFocus ? 1.5 : 1
        border.color: control.activeFocus ? control.palette.accent
                    : control.hovered ? control.palette.mid : control.palette.midlight
    }
}
