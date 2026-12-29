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
    double t, x, y, z;
    double pt, px, py, pz;
};

State operator+(const State& a, const State& b) {
    return {a.t + b.t,   a.x + b.x,   a.y + b.y,   a.z + b.z,
            a.pt + b.pt, a.px + b.px, a.py + b.py, a.pz + b.pz};
}

State operator*(const State& s, double h) {
    return {s.t * h,  s.x * h,  s.y * h,  s.z * h,
            s.pt * h, s.px * h, s.py * h, s.pz * h};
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

double evalH(double x, double y, double z, double pt, double px, double py,
             double pz, double a) {
    double rho2 = x * x + y * y + z * z;
    double u = rho2 - a * a;
    double r2 = 0.5 * (u + std::sqrt(u * u + 4.0 * a * a * z * z));
    double r = std::sqrt(r2);

    double f = (2.0 * r2 * r) / (r2 * r2 + a * a * z * z);

    double inv_r2_a2 = 1.0 / (r2 + a * a);
    double lx = (r * x + a * y) * inv_r2_a2;
    double ly = (r * y - a * x) * inv_r2_a2;
    double lz = z / r;

    double L = -pt + lx * px + ly * py + lz * pz;

    return 0.5 * (-pt * pt + px * px + py * py + pz * pz) - 0.5 * f * L * L;
}

// Hamiltionian method
State getDerivative(const State& s) {
    State deriv;

    const double a = blackhole::spin;
    const double a2 = a * a;

    const double rho2 = s.x * s.x + s.y * s.y + s.z * s.z;
    const double u = rho2 - a2;
    const double r2 = 0.5 * (u + std::sqrt(u * u + 4.0 * a2 * s.z * s.z));
    const double r = std::sqrt(r2);
    const double r3 = r2 * r;
    const double r4 = r2 * r2;

    const double D = r4 + a2 * s.z * s.z;
    const double inv_D = 1.0 / D;
    const double f = 2.0 * r3 * inv_D;

    const double inv_r2_a2 = 1.0 / (r2 + a2);
    const double inv_r = 1.0 / r;
    const double lx = (r * s.x + a * s.y) * inv_r2_a2;
    const double ly = (r * s.y - a * s.x) * inv_r2_a2;
    const double lz = s.z * inv_r;

    const double L = -s.pt + lx * s.px + ly * s.py + lz * s.pz;
    const double fL = f * L;

    deriv.t = -s.pt + f * L;
    deriv.x = s.px - f * L * lx;
    deriv.y = s.py - f * L * ly;
    deriv.z = s.pz - f * L * lz;

    // TODO: Read up on that
    const double dr_dx = (r3 * s.x) * inv_D;
    const double dr_dy = (r3 * s.y) * inv_D;
    const double dr_dz = (r * (r2 + a2) * s.z) * inv_D;

    const double inv_D2 = inv_D * inv_D;
    const double df_dr = 2.0 * r2 * (3.0 * a2 * s.z * s.z - r4) * inv_D2;
    const double df_dx = df_dr * dr_dx;
    const double df_dy = df_dr * dr_dy;
    const double df_dz = df_dr * dr_dz - (4.0 * a2 * r3 * s.z) * inv_D2;

    const double dL_dr =
        (s.px * (s.x - 2.0 * r * lx) + s.py * (s.y - 2.0 * r * ly)) *
            inv_r2_a2 -
        (s.pz * lz) * inv_r;

    const double dL_dx = (r * s.px - a * s.py) * inv_r2_a2 + dL_dr * dr_dx;
    const double dL_dy = (a * s.px + r * s.py) * inv_r2_a2 + dL_dr * dr_dy;
    const double dL_dz = s.pz * inv_r + dL_dr * dr_dz;

    const double half_L2 = 0.5 * L * L;
    deriv.pt = 0.0;
    deriv.px = half_L2 * df_dx + fL * dL_dx;
    deriv.py = half_L2 * df_dy + fL * dL_dy;
    deriv.pz = half_L2 * df_dz + fL * dL_dz;

    return deriv;
}

State step(const State& s, double dt) {
    State k1 = getDerivative(s);
    State k2 = getDerivative(s + k1 * (dt * 0.5));
    State k3 = getDerivative(s + k2 * (dt * 0.5));
    State k4 = getDerivative(s + k3 * dt);

    return s + (k1 + k2 * 2.0 + k3 * 2.0 + k4) * (dt / 6.0);
}
