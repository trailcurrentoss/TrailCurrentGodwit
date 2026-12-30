.pragma library
// Where the vehicle is along a route. The route is a line, [[lon, lat], ...],
// and on a straight road its points can be hundreds of metres apart, so the
// position is matched to the segments between them and not to the points.

var R = 6371000, RAD = Math.PI / 180;

// Degrees between two bearings, 0 to 180
function turn(a, b) { var d = Math.abs(a - b) % 360; return d > 180 ? 360 - d : d; }

// The nearest place on the segments from point lo up to point hi:
//   { i, lat, lon, d, off, left }
// i is the point the segment starts at, d the metres from the fix to the line,
// off how far the vehicle's course is from the segment's bearing (0 without a
// course) and left the metres from there to point i + 1. course is -1 when the
// vehicle is not moving. Where the route passes the same place twice, a segment
// going another way than the vehicle has to be nearer by 40 m to be taken.
function match(shape, lat, lon, course, lo, hi) {
    lo = Math.max(0, lo);
    hi = Math.min(shape.length - 1, hi);
    var kx = R * RAD * Math.cos(lat * RAD), ky = R * RAD, best = null, cost = 1e12;
    for (var i = lo; i < hi; i++) {
        var a = shape[i], b = shape[i + 1];
        var ax = (a[0] - lon) * kx, ay = (a[1] - lat) * ky, vx = (b[0] - a[0]) * kx, vy = (b[1] - a[1]) * ky;
        var len2 = vx * vx + vy * vy, t = len2 > 0 ? Math.min(1, Math.max(0, -(ax * vx + ay * vy) / len2)) : 0;
        var x = ax + t * vx, y = ay + t * vy, d = Math.sqrt(x * x + y * y);
        var off = course >= 0 && len2 > 0 ? turn(course, Math.atan2(vx, vy) / RAD) : 0;
        var c = d + (off > 60 ? 40 : 0);
        if (c < cost) {
            cost = c;
            best = { i: i, lat: lat + y / ky, lon: lon + x / kx, d: d, off: off, left: (1 - t) * Math.sqrt(len2) };
        }
    }
    return best;
}

// Whether to draw the vehicle on the route: near it and going its way. It takes
// more to let go than to take hold, so it does not flicker between the two.
function holds(m, held) { return !!m && m.d <= (held ? 35 : 25) && m.off <= (held ? 60 : 45); }
