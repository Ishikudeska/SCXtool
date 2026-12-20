import QtQuick

// A thin chevron, pointing down unless rotated.
Canvas {
    id: chevron
    property color color: "white"
    property real lineWidth: 1.6
    implicitWidth: 10
    implicitHeight: 6
    onColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset()
        c.strokeStyle = chevron.color
        c.lineWidth = chevron.lineWidth
        c.lineCap = "round"
        c.lineJoin = "round"
        const m = chevron.lineWidth
        c.beginPath()
        c.moveTo(m, m)
        c.lineTo(width / 2, height - m)
        c.lineTo(width - m, m)
        c.stroke()
    }
}
