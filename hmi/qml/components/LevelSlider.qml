import QtQuick
import Godwit

// A level the driver sets by touch: tap a point to jump there, or drag the
// handle along the bar. The whole 44 px strip takes the finger, though the bar
// drawn is thin. moved() reports 0-1; the owner applies it and feeds frac back.
// While inactive the bar is dimmed, and a touch gives refused() instead.
Item {
    id: root
    property real frac: 0
    property color fill: Theme.acc
    // A Gradient to fill with instead, such as the strip's colours in Rainbow
    property var fillGradient: undefined
    property color handle: fill
    property bool active: true
    signal moved(real frac)
    signal refused()
    readonly property bool dragging: area.pressed
    readonly property real knob: 32
    readonly property real f: Math.max(0, Math.min(1, frac))

    implicitHeight: 44
    opacity: active ? 1 : 0.55

    Rectangle {
        id: track
        anchors.verticalCenter: parent.verticalCenter
        x: root.knob / 2
        width: parent.width - root.knob
        height: 12; radius: 6
        color: Theme.track
        Rectangle {
            width: parent.width * root.f
            height: parent.height; radius: 6
            color: root.fill
            gradient: root.fillGradient
            Behavior on width { enabled: !area.pressed; NumberAnimation { duration: 200 } }
        }
    }
    Rectangle {
        width: root.knob; height: root.knob; radius: root.knob / 2
        anchors.verticalCenter: parent.verticalCenter
        x: track.width * root.f
        color: root.handle
        border.width: 4
        border.color: Theme.card
        scale: area.pressed ? 1.15 : 1
        Behavior on x { enabled: !area.pressed; NumberAnimation { duration: 200 } }
        Behavior on scale { NumberAnimation { duration: 120 } }
        // Keeps a white or pale handle visible on a light card
        Rectangle { anchors.fill: parent; radius: width / 2; color: "transparent"; border.width: 1; border.color: Theme.line }
    }
    MouseArea {
        id: area
        anchors.fill: parent
        preventStealing: true
        function at(mx) { root.moved(Math.max(0, Math.min(1, (mx - track.x) / track.width))); }
        onPressed: (m) => { if (root.active) at(m.x); else root.refused(); }
        onPositionChanged: (m) => { if (pressed && root.active) at(m.x); }
    }
}
