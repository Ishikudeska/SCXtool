import QtQuick
import QtQuick.Controls
import ScApp

// The app's button, in tiers so the main action stands out:
//   role "apply"/"needsApply"  primary: solid accent (needsApply is a pending
//                              change waiting on this action)
//   role "load" / "open"       accent: tinted accent
//   role "restore"             warning: tinted amber
//   role "danger"              danger: tinted red
//   role "ghost"               no frame until hovered
//   no role / "clear"          neutral
// A checked button reads as an accent-tinted toggle.
Button {
    id: control

    property string role: ""
    property string tip: ""

    readonly property string kind: checked ? "accent"
                                 : role === "apply" || role === "needsApply" ? "primary"
                                 : role === "load" || role === "open" ? "accent"
                                 : role === "restore" ? "warning"
                                 : role === "danger" ? "danger"
                                 : role === "ghost" ? "ghost" : "neutral"
    readonly property color tone: kind === "primary" || kind === "accent" ? Theme.accent
                                : kind === "warning" ? Theme.warning
                                : kind === "danger" ? Theme.danger : Theme.text
    readonly property bool tinted: kind === "accent" || kind === "warning" || kind === "danger"

    font.pixelSize: Theme.fontSize
    font.weight: kind === "primary" ? Font.DemiBold : Font.Medium
    padding: 6
    leftPadding: 14
    rightPadding: 14
    hoverEnabled: true

    ToolTip.visible: tip !== "" && hovered
    ToolTip.text: tip
    ToolTip.delay: 600

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.kind === "primary" ? Theme.accentText
             : control.tinted ? control.tone
             : control.kind === "ghost" && !control.hovered ? Theme.dim : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        implicitHeight: Theme.controlHeight
        implicitWidth: 72
        radius: Theme.radius
        opacity: control.enabled ? 1 : 0.4
        color: {
            switch (control.kind) {
            case "primary":
                return control.down ? Theme.accentPressed : control.hovered ? Theme.accentHover : Theme.accent
            case "neutral":
                return control.down ? Theme.borderStrong : control.hovered ? Theme.raised : Theme.button
            case "ghost":
                return control.down ? Theme.borderStrong : control.hovered ? Theme.raised : "transparent"
            }
            return Theme.alpha(control.tone, control.down ? 0.3 : control.hovered ? 0.22 : 0.13)
        }
        border.width: control.kind === "primary" || control.kind === "ghost" ? 0 : 1
        border.color: control.tinted ? Theme.alpha(control.tone, control.hovered ? 0.6 : 0.38)
                                     : control.visualFocus ? Theme.accent : Theme.border
        Behavior on color { ColorAnimation { duration: 90 } }

        // Pending changes wait on this button.
        Rectangle {
            visible: control.role === "needsApply"
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: -3
            width: 9
            height: 9
            radius: 4.5
            color: Theme.warning
            border.width: 2
            border.color: Theme.window
        }
    }
}
