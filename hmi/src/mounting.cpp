#include "mounting.h"

#include <algorithm>

namespace {
constexpr double G = 9.80665;
constexpr double SmoothS = 0.1;               // enough to take out the road's buzz
constexpr double StillS = 0.5;                // stood still this long: zero
constexpr double StillBlindS = 2.0;           // and this long when GNSS cannot say it has stopped
constexpr double StillMs = 0.45;              // m/s: 1 mph, what a poor sky reads for a stopped car
constexpr double StillDps = 2.0;              // turn rate at rest: the gyro is never quite zero
constexpr double StillAccel = 0.3;            // m/s² either side of the mean at rest
constexpr double StretchS = 1.0;              // a stretch for learning forward
constexpr double StretchDv = 0.8;             // m/s: less is noise
constexpr double StretchTurn = 4.0;           // degrees: more and the push is partly sideways
constexpr double Fade = 0.98;                 // older stretches count for less, in case it was remounted
constexpr double LearnDv = 6.0;               // m/s of speed changes before forward is trusted
constexpr double Agree = 0.85, Disagree = 0.5; // of the stretches pointing the same way
constexpr double OffG = 0.25;                 // at rest, a sensor may read this far off gravity: one read 17% high
constexpr double ScalePrior = 4.0;            // (m/s)²: the scale starts from 1, and moves as speed changes add up
constexpr double ScaleMin = 0.75, ScaleMax = 1.33;
constexpr double MovedCos = 0.94;             // cos 20 degrees: tilted more than any road, so remounted

Mounting::Vec scaled(const Mounting::Vec &a, double k) { return { a[0] * k, a[1] * k, a[2] * k }; }
Mounting::Vec plus(const Mounting::Vec &a, const Mounting::Vec &b, double k = 1)
{
    return { a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k };
}
Mounting::Vec cross(const Mounting::Vec &a, const Mounting::Vec &b)
{
    return { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
}
}

void Mounting::addImu(double t, const Vec &accel, const Vec &gyro)
{
    const double dt = t - m_t;
    m_t = t;
    if (dt <= 0 || dt > 0.5) {
        // The first, or a gap: nothing carries over it
        m_stillFor = 0;
        m_fromSpeed = -1;
        return;
    }

    // Standing still
    const bool still = (m_fix ? m_stopped : true) && norm(gyro) < StillDps
        && (m_stillFor <= 0 || norm(plus(accel, m_stillMean, -1)) < StillAccel);
    if (!still) {
        m_stillFor = 0;
    } else {
        m_stillMean = m_stillFor <= 0 ? accel : plus(scaled(m_stillMean, 1 - dt / (StillS + dt)), accel, dt / (StillS + dt));
        m_stillFor += dt;
        if (m_stillFor >= (m_fix ? StillS : StillBlindS) && std::abs(norm(m_stillMean) - G) < OffG * G) {
            m_rest = m_stillMean;
            m_up = scaled(m_rest, 1 / norm(m_rest));
            m_zeroed = true;
            if (norm(m_fwdUp) > 0 && dot(m_fwdUp, m_up) < MovedCos)
                forget();
        }
    }
    if (!m_zeroed)
        return;

    Vec a = plus(accel, m_rest, -1);
    a = plus(a, m_up, -dot(a, m_up));
    m_g = plus(m_g, plus(a, m_g, -1), dt / (SmoothS + dt));
    m_push = plus(m_push, a, dt);
    m_turned += dot(gyro, m_up) * dt;
}

void Mounting::addSpeed(double t, double speed, bool fix)
{
    m_fix = fix;
    m_stopped = fix && speed < StillMs;
    if (!fix || !m_zeroed) {
        m_fromSpeed = -1;
        return;
    }
    if (m_fromSpeed >= 0 && t - m_from < StretchS)
        return;
    if (m_fromSpeed >= 0 && t - m_from < 2 * StretchS)
        learn(speed - m_fromSpeed);
    m_from = t;
    m_fromSpeed = speed;
    m_push = {};
    m_turned = 0;
}

void Mounting::learn(double dv)
{
    const double push = norm(m_push);
    if (std::abs(dv) < StretchDv || std::abs(m_turned) > StretchTurn || push < 0.5 * std::abs(dv) || push > 2 * std::abs(dv))
        return;
    m_sum = plus(scaled(m_sum, Fade), m_push, dv);
    m_weight = m_weight * Fade + push * std::abs(dv);
    m_sumDv2 = m_sumDv2 * Fade + dv * dv;
    m_seen += std::abs(dv);
    const double agreed = norm(m_sum) / m_weight;
    if (agreed < Disagree) {
        forget();
        return;
    }
    if (!m_known && (m_seen < LearnDv || agreed < Agree))
        return;
    const Vec flat = plus(m_sum, m_up, -dot(m_sum, m_up));
    if (norm(flat) <= 0)
        return;
    m_fwd = scaled(flat, 1 / norm(flat));
    m_fwdUp = m_up;
    m_known = true;
}

void Mounting::forget()
{
    m_known = false;
    m_fwd = m_fwdUp = m_sum = {};
    m_weight = m_seen = m_sumDv2 = 0;
}

void Mounting::restore(const Vec &forward, const Vec &up, double scale)
{
    if (scale < ScaleMin || scale > ScaleMax || std::abs(norm(forward) - 1) > 0.01 || std::abs(norm(up) - 1) > 0.01)
        return;
    m_fwd = forward;
    m_fwdUp = up;
    m_known = true;
    // Worth a few stretches: sure enough to use, easy enough to correct
    m_sumDv2 = 20;
    m_weight = (m_sumDv2 + ScalePrior) / scale - ScalePrior;
    m_sum = scaled(forward, m_weight);
    m_seen = LearnDv;
}

double Mounting::scale() const
{
    return m_known ? std::clamp((m_sumDv2 + ScalePrior) / (dot(m_sum, m_fwd) + ScalePrior), ScaleMin, ScaleMax) : 1;
}

double Mounting::forward() const { return ready() ? scale() * dot(m_g, m_fwd) / G : 0; }

double Mounting::lateral() const { return ready() ? scale() * dot(m_g, cross(m_fwd, m_up)) / G : 0; }
