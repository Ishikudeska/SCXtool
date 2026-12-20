pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

// A hairline divider with a wider grab area that lights up when dragged.
T.SplitView {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: Math.max(implicitBackgroundHeight + topInset + bottomInset,
                             implicitContentHeight + topPadding + bottomPadding)

    handle: Item {
        id: grip
        readonly property bool pressed: T.SplitHandle.pressed
        readonly property bool hovered: T.SplitHandle.hovered
        readonly property bool horizontal: control.orientation === Qt.Horizontal
        implicitWidth: horizontal ? 8 : control.width
        implicitHeight: horizontal ? control.height : 8
        Rectangle {
            anchors.centerIn: parent
            width: grip.horizontal ? (grip.pressed ? 2 : 1) : parent.width
            height: grip.horizontal ? parent.height : (grip.pressed ? 2 : 1)
            color: grip.pressed || grip.hovered ? control.palette.accent : control.palette.midlight
        }
    }
}
