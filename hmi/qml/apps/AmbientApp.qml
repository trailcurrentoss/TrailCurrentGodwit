import QtQuick
import Godwit
import "../Ring.js" as Ring

// Ambient lighting: a colour from the wheel, or the strip's rainbow, at a
// brightness. Every change is sent to the Tributary dev board
// (src/tributary.h); nothing reports back, so the screen shows what was sent.
// The wheel's mapping (hue clockwise from red at the top, white at the centre)
// is the one tools/art/colour_wheel.py draws and Ring.hsv sends.
AppPage {
    id: page
    readonly property var am: Hmi.ambient
    readonly property bool lit: am.on
    readonly property color col: Ring.hsv(am.h, am.s)
    // Why nothing can be sent, on the head unit; the simulator just shows it
    readonly property string why: Hmi.tcLive ? TrailCurrent.blocked : ""
    readonly property string art: "../../assets/ambient/"

    Card {
        id: wheelCard
        anchors.left: parent.left
        anchors.right: detail.left
        anchors.rightMargin: 24
        height: parent.height

        Text { x: 22; y: 22; text: "Colour"; color: Theme.tx2; font.pixelSize: 15; font.weight: Font.DemiBold }
        Text {
            x: 22
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 22
            width: 130
            wrapMode: Text.WordWrap
            text: page.why !== "" ? "Nothing can be sent right now."
                : page.am.rainbow && page.lit ? "Tap a colour to stop the rainbow."
                : "Tap or drag. The edge is full colour, the centre is white."
            color: Theme.tx2
            font.pixelSize: 14
            lineHeight: 1.1
        }

        Item {
            id: wheel
            readonly property real r: width / 2
            width: 380; height: 380
            anchors.centerIn: parent

            Image {
                id: disc
                anchors.fill: parent
                source: page.art + "colour_wheel.png"
                sourceSize: Qt.size(760, 760)
                smooth: true
                mipmap: true
                opacity: page.lit && page.why === "" ? 1 : 0.32
                Behavior on opacity { NumberAnimation { duration: 250 } }
                // The rainbow laps in 3.6 s, as Tributary's does. The angle is
                // a binding that is exactly 0 whenever it is not spinning: the
                // picture must line up with where a finger picks, and a
                // RotationAnimator writes its last angle back after it stops,
                // leaving the wheel turned (blue picked as purple).
                readonly property bool spinning: page.lit && page.am.rainbow && page.why === ""
                property real phase: 0
                rotation: spinning ? phase : 0
                NumberAnimation on phase {
                    running: disc.spinning
                    from: 0; to: 360
                    duration: 3600
                    loops: Animation.Infinite
                }
            }

            // Where the colour sent sits on the wheel
            Rectangle {
                id: bead
                readonly property real rad: page.am.h * Math.PI / 180
                readonly property real rr: wheel.r * page.am.s
                x: wheel.r + rr * Math.sin(rad) - width / 2
                y: wheel.r - rr * Math.cos(rad) - height / 2
                width: 41; height: 41; radius: 20.5
                color: Qt.rgba(0, 0, 0, 0.35)
                opacity: page.lit && !page.am.rainbow ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 200 } }
                Rectangle {
                    anchors.centerIn: parent
                    width: 38; height: 38; radius: 19
                    color: page.col
                    border.width: 4
                    border.color: "#ffffff"
                }
            }

            MouseArea {
                anchors.fill: parent
                preventStealing: true
                property bool picking: false
                function pick(mx, my) {
                    var dx = mx - wheel.r, dy = my - wheel.r;
                    var h = (Math.atan2(dx, -dy) * 180 / Math.PI + 360) % 360;
                    Hmi.ambientPick(Math.round(h), Math.min(1, Math.hypot(dx, dy) / wheel.r));
                }
                onPressed: function (m) {
                    // A press in the corners, off the wheel, is not a pick
                    picking = Math.hypot(m.x - wheel.r, m.y - wheel.r) <= wheel.r + 12;
                    if (!picking) { m.accepted = false; return; }
                    // One toast for the reason, not one for every move
                    if (page.why !== "") { picking = false; Hmi.toast(page.why); return; }
                    pick(m.x, m.y);
                }
                onPositionChanged: function (m) { if (picking) pick(m.x, m.y); }
                onReleased: picking = false
                onCanceled: picking = false
            }
        }
    }

    Card {
        id: detail
        anchors.right: parent.right
        width: 290
        height: parent.height
        selected: Hmi.edit

        Column {
            x: 22; y: 22
            width: parent.width - 44
            spacing: 8
            Text { text: "Ambient"; color: Theme.tx; font.pixelSize: 28; font.weight: Font.Bold; font.letterSpacing: -0.4 }

            // Solid · Orange / Rainbow / Off
            Rectangle {
                width: chip.implicitWidth + 24; height: 30; radius: 15
                color: Theme.track
                Row {
                    id: chip
                    anchors.centerIn: parent
                    spacing: 8
                    Item {
                        width: 12; height: 12
                        anchors.verticalCenter: parent.verticalCenter
                        Rectangle { anchors.fill: parent; radius: 6; visible: !(page.lit && page.am.rainbow); color: page.lit ? page.col : Theme.line; border.width: 1; border.color: Qt.rgba(0, 0, 0, 0.18) }
                        Image { anchors.fill: parent; visible: page.lit && page.am.rainbow; source: page.art + "colour_wheel.png"; sourceSize: Qt.size(24, 24); smooth: true }
                    }
                    Text {
                        text: !page.lit ? "Off" : page.am.rainbow ? "Rainbow" : "Solid · " + Ring.colourName(page.am.h, page.am.s)
                        color: Theme.tx2; font.pixelSize: 14; font.weight: Font.DemiBold
                    }
                }
            }

            Num {
                width: parent.width
                height: 74
                verticalAlignment: Text.AlignVCenter
                text: page.lit ? page.am.b + "%" : "Off"
                font.pixelSize: page.lit ? 72 : 44
                font.letterSpacing: page.lit ? -2 : -1
            }

            // Brightness: drag or tap the bar, filled in the colour sent (the
            // strip's colours while Rainbow is on); far left is Off
            LevelSlider {
                width: parent.width
                frac: page.lit ? page.am.b / 100 : 0
                fill: page.col
                fillGradient: page.am.rainbow ? rainbowStops : undefined
                handle: page.lit && !page.am.rainbow ? page.col : "#ffffff"
                active: page.why === ""
                onMoved: (f) => Hmi.ambientSetPct(f * 100)
                onRefused: Hmi.toast(page.why)
                Gradient {
                    id: rainbowStops
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0; color: "#ff0000" }
                    GradientStop { position: 0.17; color: "#ffff00" }
                    GradientStop { position: 0.33; color: "#00ff00" }
                    GradientStop { position: 0.5; color: "#00ffff" }
                    GradientStop { position: 0.67; color: "#0000ff" }
                    GradientStop { position: 0.83; color: "#ff00ff" }
                    GradientStop { position: 1; color: "#ff0000" }
                }
            }

            Text {
                visible: page.why !== ""
                width: parent.width
                wrapMode: Text.WordWrap
                topPadding: 6
                text: page.why
                color: Theme.warn
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }

            // And in the same 5% steps as the knob
            Row {
                visible: page.why === ""
                spacing: 12
                topPadding: -8
                Repeater {
                    model: [-1, 1]
                    delegate: Rectangle {
                        id: dimBtn
                        required property int modelData
                        width: 64; height: 52; radius: 26
                        color: dimTap.pressed ? Theme.accSoft : Theme.track
                        Icon { anchors.centerIn: parent; name: dimBtn.modelData < 0 ? "chevron-back" : "chevron-forward"; size: 22 }
                        TapHandler { id: dimTap; onTapped: Hmi.ambientStep(dimBtn.modelData) }
                    }
                }
            }
        }

        Rectangle {
            x: 22; y: 298
            width: parent.width - 44; height: 56; radius: 28
            color: Theme.track
            opacity: page.why === "" ? 1 : 0.55
            Text { x: 22; anchors.verticalCenter: parent.verticalCenter; text: "Rainbow"; color: Theme.tx; font.pixelSize: 17; font.weight: Font.Bold }
            Switch { anchors.right: parent.right; anchors.rightMargin: 12; anchors.verticalCenter: parent.verticalCenter; on: page.am.rainbow }
            TapHandler { onTapped: Hmi.ambientRainbow() }
        }

        Rectangle {
            x: 22
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 22
            width: parent.width - 44; height: 56; radius: 28
            color: Theme.track
            opacity: page.why === "" ? 1 : 0.55
            Text { anchors.centerIn: parent; text: page.lit ? "Turn Off" : "Turn On"; color: Theme.tx; font.pixelSize: 17; font.weight: Font.Bold }
            TapHandler { onTapped: Hmi.ambientPower() }
        }
    }
}
