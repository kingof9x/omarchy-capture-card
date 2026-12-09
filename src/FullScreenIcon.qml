import QtQuick

// The icon of the full screen button: four corner brackets.
// When inward is false, the brackets point out (enter full screen).
// When inward is true, the brackets point in (leave full screen).
Canvas {
    id: icon
    property bool inward: false
    property color color: "white"
    onInwardChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.strokeStyle = color
        ctx.lineWidth = 2
        ctx.lineCap = "square"
        // a is the length of each arm. m keeps the line inside the canvas.
        const w = width, h = height, a = Math.round(width * 0.3), m = 1
        // Each corner: its x and y, and the direction of its arms (1 or -1).
        const corners = [[m, m, 1, 1], [w - m, m, -1, 1], [m, h - m, 1, -1], [w - m, h - m, -1, -1]]
        for (const c of corners) {
            const x = inward ? c[0] + c[2] * a : c[0]
            const y = inward ? c[1] + c[3] * a : c[1]
            const dx = inward ? -c[2] * a : c[2] * a
            const dy = inward ? -c[3] * a : c[3] * a
            ctx.beginPath()
            ctx.moveTo(x + dx, y)
            ctx.lineTo(x, y)
            ctx.lineTo(x, y + dy)
            ctx.stroke()
        }
    }
}
