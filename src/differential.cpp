#include <SFML/Graphics.hpp>
#include <SFML/System/Vector2.hpp>
#include <algorithm>
#include <cmath>
#include <deque>
#include <iostream>

#include "constants.hpp"

using globals::c;
using globals::G;

using blackhole::schwarzschildRadius;

double get_init_time_vel(double f, double vr, double r, double vt, double t,
                         double vp) {
    if (f <= 0.0)
        return 0.0;
    return std::sqrt(1 / f *
                     (vr * vr / f + r * r * vt * vt +
                      r * r * std::sin(t) * std::sin(t) * vp * vp));
}

std::pair<double, double> cart2polar(sf::Vector2<double> pos) {
    return {pos.length(), std::atan2(pos.y, pos.x)};
}

struct State {
    double t, r, th, ph, vt, vr, vth, vph;
};

State operator+(const State& a, const State& b) {
    return {a.t + b.t,   a.r + b.r,   a.th + b.th,   a.ph + b.ph,
            a.vt + b.vt, a.vr + b.vr, a.vth + b.vth, a.vph + b.vph};
}
State operator*(const State& s, double h) {
    return {s.t * h,  s.r * h,  s.th * h,  s.ph * h,
            s.vt * h, s.vr * h, s.vth * h, s.vph * h};
}

struct RGBA {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;
    std::uint8_t a;
};

RGBA operator+(const RGBA& fg, const RGBA& bg) {
    float fa = std::clamp(fg.a / 255.0f, 0.0f, 1.0f);
    float ba = std::clamp(bg.a / 255.0f, 0.0f, 1.0f);

    float outA = fa + ba * (1.0f - fa);
    if (outA < 1.0e-6f) {
        return RGBA{0, 0, 0, 0};
    }

    auto blendChannel = [&](std::uint8_t f, std::uint8_t b) -> std::uint8_t {
        float val = (f * fa + b * ba * (1.0f - fa)) / outA;
        return static_cast<std::uint8_t>(
            std::clamp(std::round(val), 0.0f, 255.0f));
    };

    return RGBA{blendChannel(fg.r, bg.r), blendChannel(fg.g, bg.g),
                blendChannel(fg.b, bg.b),
                static_cast<std::uint8_t>(
                    std::clamp(std::round(outA * 255.0f), 0.0f, 255.0f))};
}

struct Particle {
    State s;
    std::deque<sf::Vector2<double>> trail;
    std::vector<RGBA> colors;
};

// Makes use of my terminal emulator's ability to print "[symbol] dot" with the
// dot above the symbol and similar. May not work for everyone though
void printState(const State& s) {
    std::cout << std::fixed << std::setprecision(4)
              << "Pos:  t = " << std::setw(9) << s.t
              << " | r = " << std::setw(9) << s.r << " | θ = " << std::setw(9)
              << s.th << " | φ = " << std::setw(9) << s.ph << "\n"
              << "Vel:  t\u0307 = " << std::setw(9) << s.vt
              << " | r\u0307 = " << std::setw(9) << s.vr
              << " | θ\u0307 = " << std::setw(9) << s.vth
              << " | φ\u0307 = " << std::setw(9) << s.vph << "\n\n";
}

// Solutions to the geodesic equation in the schwarzschild metric
State getDerivative(const State& s) {
    State deriv;

    deriv.t = s.vt;
    deriv.r = s.vr;
    deriv.th = s.vth;
    deriv.ph = s.vph;

    const double rs = schwarzschildRadius;
    if (s.r <= rs * 1.001) {
        return {0, 0, 0, 0, 0, 0, 0, 0};
    }

    const double f = 1 - rs / s.r;

    double sin_th = std::sin(s.th);
    if (std::abs(sin_th) < 1e-6) {
        sin_th = (sin_th >= 0.0) ? 1e-6 : -1e-6;
    }

    double cos_th = std::cos(s.th);

    deriv.vt = -rs / (s.r * s.r * f) * s.vt * s.vr;
    deriv.vr = -rs * f / (2.0 * s.r * s.r) * s.vt * s.vt +
               rs / (2.0 * s.r * s.r * f) * s.vr * s.vr +
               s.r * f * (s.vth * s.vth + sin_th * sin_th * s.vph * s.vph);

    deriv.vth = -2.0 / s.r * s.vr * s.vth + sin_th * cos_th * s.vph * s.vph;

    deriv.vph =
        -2.0 / s.r * s.vr * s.vph - 2.0 * (cos_th / sin_th) * s.vth * s.vph;
    2.0 * (cos_th / sin_th) * s.vth* s.vph;

    return deriv;
}

State step(const State& s, double dt) {
    State k1 = getDerivative(s);
    State k2 = getDerivative(s + k1 * (dt * 0.5));
    State k3 = getDerivative(s + k2 * (dt * 0.5));
    State k4 = getDerivative(s + k3 * dt);

    return s + (k1 + k2 * 2.0 + k3 * 2.0 + k4) * (dt / 6.0);
}

void calculate_ray() {
    const double schwarzschildRadius = 1.0; // m
    const double mass = 6.7329e+26;         // kg
    const double standardGravity = G * mass;
    float scalingFactor = 20.0; // pixels/m

    double pos_t = 0;
    double pos_r = 10;
    double pos_th = 0;

    double f = 1 - schwarzschildRadius / pos_r;

    double dist = (3.0 * std::sqrt(3.0) / 2) - 0.005963524;
    double alpha = std::asin(dist / pos_r);
    double vel_r = -c * std::cos(alpha);
    double vel_th = (c * std::sin(alpha)) / pos_r;
    double vel_t = get_init_time_vel(f, vel_r, pos_r, vel_th, pos_th, 0.0);
    sf::Vector2<double> pos = {pos_r * std::cos(pos_th),
                               pos_r * std::sin(pos_th)};

    State s = {pos_t, pos_r, pos_th, 0, vel_t, vel_r, vel_th, 0};
    while (1) {
        s = step(s, 1e-9);
        printState(s);
    }
}
