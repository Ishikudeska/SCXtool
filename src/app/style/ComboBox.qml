pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import QtQuick.Templates as T

T.ComboBox {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding,
                             implicitIndicatorHeight + topPadding + bottomPadding)

    padding: 4
    spacing: 8
    hoverEnabled: true
    leftPadding: padding + (!control.mirrored || !indicator || !indicator.visible ? 0 : indicator.width + spacing)
    rightPadding: padding + 6 + (control.mirrored || !indicator || !indicator.visible ? 0 : indicator.width + spacing)

    delegate: ItemDelegate {
        required property var model
        required property int index
        width: ListView.view.width
        text: model[control.textRole]
        font.weight: control.currentIndex === index ? Font.DemiBold : Font.Normal
        palette.text: control.currentIndex === index ? control.palette.accent : control.palette.text
        highlighted: control.highlightedIndex === index
        hoverEnabled: control.hoverEnabled
    }

    indicator: Chevron {
        x: control.mirrored ? control.padding + 6 : control.width - width - control.padding - 6
        y: control.topPadding + (control.availableHeight - height) / 2
        color: control.popup.visible ? control.palette.accent : control.palette.dark
        rotation: control.popup.visible ? 180 : 0
        opacity: control.enabled ? 1 : 0.4
        Behavior on rotation { NumberAnimation { duration: 120 } }
    }

    contentItem: T.TextField {
        leftPadding: !control.mirrored ? 8 : control.editable && activeFocus ? 3 : 1
        rightPadding: control.mirrored ? 8 : control.editable && activeFocus ? 3 : 1
        topPadding: 6 - control.padding
        bottomPadding: 6 - control.padding
        text: control.editable ? control.editText : control.displayText
        enabled: control.editable
        autoScroll: control.editable
        readOnly: control.down
        inputMethodHints: control.inputMethodHints
        validator: control.validator
        selectByMouse: control.selectTextByMouse
        font: control.font
        color: control.palette.text
        selectionColor: control.palette.highlight
        selectedTextColor: control.palette.highlightedText
        verticalAlignment: Text.AlignVCenter
        opacity: control.enabled ? 1 : 0.5
    }

    background: Rectangle {
        implicitWidth: 140
        implicitHeight: 32
        radius: 6
        color: control.editable ? control.palette.base
             : control.down ? control.palette.mid
             : control.hovered ? control.palette.light : control.palette.button
        border.width: 1
        border.color: control.popup.visible || control.visualFocus || (control.editable && control.activeFocus)
                      ? control.palette.accent : control.palette.midlight
        opacity: control.enabled ? 1 : 0.6
        visible: !control.flat || control.down
        Behavior on color { ColorAnimation { duration: 90 } }
    }

    popup: T.Popup {
        y: control.height + 4
        width: Math.max(control.width, 160)
        height: Math.min(contentItem.implicitHeight + topPadding + bottomPadding,
                         (T.Overlay.overlay ? T.Overlay.overlay.height : Infinity) - topMargin - bottomMargin)
        topMargin: 8
        bottomMargin: 8
        padding: 4
        font: control.font
        palette: control.palette

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.delegateModel
            currentIndex: control.highlightedIndex
            highlightMoveDuration: 0
            spacing: 1
            T.ScrollIndicator.vertical: ScrollIndicator { }
        }

        background: Rectangle {
            radius: 8
            color: control.palette.button
            border.color: control.palette.mid
            layer.enabled: true
            layer.effect: MultiEffect {
                shadowEnabled: true
                shadowColor: control.palette.shadow
                shadowBlur: 0.6
                shadowVerticalOffset: 4
            }
        }
    }
}
