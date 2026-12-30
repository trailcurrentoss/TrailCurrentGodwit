#pragma once

#include <array>
#include <cmath>

// Turns an accelerometer's readings into the vehicle's g-forces, however the
// sensor is mounted. Nobody has to set anything:
//
//   Up comes from gravity. Each time the vehicle stands still the reading is
//   taken as "no g-force", which also takes out the slope it stands on.
//
//   Forward comes from GNSS. Speeding up or braking in a straight line pushes
//   the sensor along the vehicle, so which way it was pushed, compared with
//   how the speed changed, is which way forward is. A few of those settle it.
//
//   So does scale: a BNO055 can read well over a tenth high or low, and how
//   far the speed really changed corrects it.
//
// Times are in seconds, on any clock that both use.
class Mounting
{
public:
    using Vec = std::array<double, 3>;

    // The sensor's acceleration (m/s², gravity included) and turn rate (deg/s)
    void addImu(double t, const Vec &accel, const Vec &gyro);
    // The speed, m/s; without a fix it is not used
    void addSpeed(double t, double speed, bool fix);

    // Up is known: it has stood still at least once
    bool zeroed() const { return m_zeroed; }
    // So is forward
    bool ready() const { return m_zeroed && m_known; }

    // g, smoothed: positive to the right, and speeding up
    double lateral() const;
    double forward() const;

    // Forward and up as the sensor sees them, to keep between starts
    Vec forwardAxis() const { return m_fwd; }
    Vec upAxis() const { return m_fwdUp; }
    double scale() const;
    void restore(const Vec &forward, const Vec &up, double scale);

    static double dot(const Vec &a, const Vec &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
    static double norm(const Vec &a) { return std::sqrt(dot(a, a)); }

private:
    void learn(double dv);
    void forget();

    Vec m_rest {};                 // the reading at rest: gravity, seen by the sensor
    Vec m_up {};
    bool m_zeroed = false;
    Vec m_g {};                    // acceleration in the horizontal plane, smoothed
    double m_t = 0;                // of the last reading

    bool m_stopped = false;        // by GNSS
    bool m_fix = false;
    double m_stillFor = 0;         // seconds it has stood still so far
    Vec m_stillMean {};

    // One stretch of about a second, for learning which way is forward
    double m_from = 0, m_fromSpeed = -1;
    Vec m_push {};                 // the acceleration added up over it
    double m_turned = 0;           // degrees

    bool m_known = false;
    Vec m_fwd {}, m_fwdUp {};
    Vec m_sum {};                  // pushes times the changes of speed
    double m_weight = 0;           // what the sum would be if they all agreed
    double m_sumDv2 = 0;           // the changes of speed, squared
    double m_seen = 0;             // m/s of speed changes so far
};
