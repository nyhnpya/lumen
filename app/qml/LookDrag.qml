import QtQuick

// Dragging a tile's look onto another light or room; declared inside the tile, it works on the tile itself (a layer
// over the tile would keep taps from its MouseArea). With a mouse the drag starts as soon as the pointer moves. On a
// touch screen a swipe scrolls the page, so the finger rests on the tile for a moment first: the tile's MouseArea
// reports the hold, the tile dims, and from then on the page can't take the finger back. Moving then drags; lifting
// without moving is a tap (a deliberate tap on a wall screen can last longer than the hold).
DragHandler {
    id: look

    property var host: null                 // the page: beginDrag(), moveDrag(), endDrag()
    property var what: null                 // function returning { name, serials, color, lit }
    property MouseArea tileArea: null       // the tile's own MouseArea
    property bool allowed: true             // false while the tile can't give its look (offline)
    property bool held: false
    property bool dragging: false
    property point pressedAt
    readonly property bool busy: active || held
    signal tapped()

    target: null
    enabled: allowed && host !== null && !held
    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
    // Once dragging, the page's scrolling can't take the pointer back.
    grabPermissions: PointerHandler.CanTakeOverFromAnything
    onActiveChanged: active ? host.beginDrag(what(), centroid.scenePosition) : host.endDrag(true)
    onCentroidChanged: if (active) host.moveDrag(centroid.scenePosition)

    function finish(drop) {
        held = false
        if (tileArea)
            tileArea.preventStealing = false
        if (dragging) {
            dragging = false
            host.endDrag(drop)
        }
    }

    property Connections touch: Connections {
        target: look.tileArea
        function onPressAndHold(m) {
            if (look.active)
                return
            // Held, a tile that can't be dragged (offline, or not on a page that copies looks) still takes the tap.
            look.tileArea.preventStealing = look.allowed && look.host !== null
            look.pressedAt = Qt.point(m.x, m.y)
            look.held = true
        }
        function onPositionChanged(m) {
            if (!look.held)
                return
            const at = look.tileArea.mapToItem(null, m.x, m.y)
            if (look.dragging) {
                look.host.moveDrag(at)
            } else if (look.tileArea.preventStealing && Math.hypot(m.x - look.pressedAt.x, m.y - look.pressedAt.y) > 10) {
                look.dragging = true
                look.host.beginDrag(look.what(), at)
            }
        }
        function onReleased(m) {
            if (!look.held)
                return
            const wasDrag = look.dragging
            look.finish(true)
            if (!wasDrag)
                look.tapped()
        }
        function onCanceled() {
            if (look.held)
                look.finish(false)
        }
    }
}
