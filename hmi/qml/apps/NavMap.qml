import QtQuick
import MapLibre 4.0
import Godwit
import "../DemoData.js" as D

// Offline vector map: OpenMapTiles PMTiles from the installed map bundle.
// Kept in its own file so the HMI still runs where MapLibre is not built.
MapLibre {
    id: map

    // Read once, when the map is made; NavApp makes a new map for a new theme
    style: Theme.dark ? Config.mapStyleDark : Config.mapStyleLight
    // Where the map this one replaces was looking ({ center, zoom }), if any
    property var camera: null
    // Set once, not bound: a changed coordinate or zoomLevel makes the next
    // frame jump the camera, which cancels any ease in flight (the 2D/3D pitch
    // among them) and would pull a panned map back to the vehicle on every
    // fix. Afterwards the camera moves only through Hmi.mapEase: following
    // the vehicle (Hmi.follow, off once the map is dragged), Recenter, the
    // knobs and Start.
    Component.onCompleted: {
        // A trail asked for before the first map was made
        var c = camera || Hmi.mapTarget;
        coordinate = c ? c.center : Hmi.mapPos;
        zoomLevel = c ? c.zoom : Hmi.nav.zoom;
    }

    // A style can carry its own camera; the knobs own it here, so reapply
    // the HMI's view whenever a style (light or dark) finishes loading
    onStyleLoadedChanged: if (styleLoaded) easeTo({ center: coordinate, zoom: zoomLevel, pitch: Hmi.nav.view === "3D" ? 55 : 0,
                                                                bearing: Hmi.nav.up === "heading" ? Hmi.heading : 0 }, { duration: 0 })

    Connections {
        target: Hmi
        function onMapEase(camera, duration) { map.easeMore(camera, duration); }
        // Each ease replaces the one before it, whatever that was changing. So
        // while a zoom, tilt or turn is under way, following carries it along.
        function onMapFollow(camera) {
            var left = map.easeEnd - Date.now();
            if (left > 0 && left <= 1000) map.easeTo(Object.assign({}, map.easing, camera), { duration: Math.max(left, map.followMs) });
            else map.easeTo(camera, { duration: map.followMs });
        }
    }
    // Long enough to smooth the steps between fixes 40 ms apart, short enough
    // to keep up with the vehicle
    readonly property int followMs: 120
    // The zoom, tilt and turn of the ease under way, and when it ends (ms)
    property var easing: ({})
    property double easeEnd: 0
    function easeMore(camera, duration) {
        var now = Date.now(), all = Object.assign(now < easeEnd ? Object.assign({}, easing) : {}, camera);
        easeTo(all, { duration: duration });
        delete all.center;
        easing = all;
        easeEnd = now + duration;
    }

    // The route being previewed in search, else the active one
    readonly property var routeShape: Hmi.navSearch && Router.route.shape ? Router.route.shape
                                      : Hmi.routeActive ? Hmi.routeShape : []

    Style {
        // The trails that are on, beneath the route so guidance stays on top.
        // Thinner than the route, and cased in the map's own background so any
        // color separates from the roads beneath it.
        SourceParameter {
            styleId: "godwit-trails"
            type: "geojson"
            property var data: Trails.overlay
            onDataChanged: updateNotify()
        }
        LayerParameter {
            styleId: "godwit-trails-casing"
            type: "line"
            property string source: "godwit-trails"
            layout: { "line-cap": "round", "line-join": "round" }
            paint: { "line-color": Theme.dark ? "#000000" : "#ffffff", "line-opacity": 0.85,
                     "line-width": ["interpolate", ["linear"], ["zoom"], 4, 5, 10, 8] }
        }
        LayerParameter {
            styleId: "godwit-trails-line"
            type: "line"
            property string source: "godwit-trails"
            layout: { "line-cap": "round", "line-join": "round" }
            paint: { "line-color": ["get", "color"], "line-width": ["interpolate", ["linear"], ["zoom"], 4, 3, 10, 5] }
        }
        // The route being recorded, so far
        SourceParameter {
            styleId: "godwit-recording"
            type: "geojson"
            property var data: Trails.recordedLine
            onDataChanged: updateNotify()
        }
        LayerParameter {
            styleId: "godwit-recording-line"
            type: "line"
            property string source: "godwit-recording"
            layout: { "line-cap": "butt", "line-join": "round" }
            paint: { "line-color": "#E53935", "line-width": 5, "line-dasharray": [1.5, 1] }
        }
        SourceParameter {
            styleId: "godwit-route"
            type: "geojson"
            property var data: map.routeShape.length > 1
                ? { type: "Feature", properties: {}, geometry: { type: "LineString", coordinates: map.routeShape } }
                : { type: "FeatureCollection", features: [] }
            onDataChanged: updateNotify()
        }
        LayerParameter {
            styleId: "godwit-route-line"
            type: "line"
            property string source: "godwit-route"
            layout: { "line-cap": "round", "line-join": "round" }
            paint: { "line-color": "#52A441", "line-width": 7, "line-opacity": 0.9 }
        }
        // The vehicle: on the route while following it, else where the
        // receiver puts it
        SourceParameter {
            styleId: "godwit-vehicle"
            type: "geojson"
            property var data: { var p = Hmi.mapPos; return { type: "Feature", properties: {},
                                                             geometry: { type: "Point", coordinates: [p[1], p[0]] } }; }
            onDataChanged: updateNotify()
        }
        LayerParameter {
            styleId: "godwit-vehicle-halo"
            type: "circle"
            property string source: "godwit-vehicle"
            paint: { "circle-radius": 20, "circle-color": "#52A441", "circle-opacity": 0.22 }
        }
        LayerParameter {
            styleId: "godwit-vehicle-dot"
            type: "circle"
            property string source: "godwit-vehicle"
            paint: { "circle-radius": 10, "circle-color": "#52A441", "circle-stroke-width": 4, "circle-stroke-color": "#ffffff" }
        }
    }

    PinchHandler {
        id: pinch
        target: null
        grabPermissions: PointerHandler.TakeOverForbidden
        onScaleChanged: (delta) => {
            // The fingers have the zoom now
            map.easeEnd = 0;
            map.scale(delta, pinch.centroid.position);
            // Only a pinch gives a true zoomLevel: during an ease it lags. Held to
            // the knob's range, or the knob's next click could go the wrong way.
            var z = Math.min(Math.max(map.zoomLevel, Hmi.navZoomMin), Hmi.navZoomMax);
            if (z !== map.zoomLevel) map.scale(Math.pow(2, z - map.zoomLevel), pinch.centroid.position);
            Hmi.navPinched(z);
        }
    }
    DragHandler {
        target: null
        // Looking around stops the map following the vehicle until Recenter
        onActiveChanged: if (active) Hmi.follow = false
        // With no target the delta is in window coordinates. Turned into the
        // map's own, so the map stays under the finger when the screen is
        // rotated (GODWIT_ROTATION) or scaled to a panel other than 1024x600.
        onTranslationChanged: (delta) => {
            var o = map.mapFromItem(null, 0, 0), d = map.mapFromItem(null, delta.x, delta.y);
            map.pan(Qt.point(d.x - o.x, d.y - o.y));
        }
    }
}
