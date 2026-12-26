#pragma once

#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Vector2.hpp>
#include <deque>
#include <vector>

double get_init_time_vel(double f, double vr, double r, double vt, double t,
                         double vp);

std::pair<double, double> cart2polar(sf::Vector2<double> pos);

struct State {
    double t, r, th, ph, vt, vr, vth, vph;
};

State operator+(const State& a, const State& b);
State operator*(const State& s, double h);

struct RGBA {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;
    std::uint8_t a;
};

RGBA operator+(const RGBA& fg, const RGBA& bg);

struct Particle {
    State s;
    std::deque<sf::Vector2<double>> trail;
    std::vector<RGBA> colors;
};

void printState(const State& s);

State getDerivative(const State& s);

State step(const State& s, double dt);

void calculate_ray();
