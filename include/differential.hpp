#pragma once

#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Vector2.hpp>
#include <deque>

double get_init_time_vel(double f, double vr, double r, double vt, double t,
                         double vp);

std::pair<double, double> cart2polar(sf::Vector2<double> pos);

struct State {
    double t, r, th, ph, vt, vr, vth, vph;
};

State operator+(const State& a, const State& b);
State operator*(const State& s, double h);

struct Particle {
    State s;
    std::deque<sf::Vector2<double>> trail;
    sf::Color color;
};

void printState(const State& s);

State getDerivative(const State& s);

State step(const State& s, double dt);

void calculate_ray();
