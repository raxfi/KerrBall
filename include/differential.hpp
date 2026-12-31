#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/System/Vector2.hpp>
#include <cmath>
#include <deque>

#include "graphics.hpp"

std::pair<double, double> cart2polar(sf::Vector2<double> pos);

struct State {
    double t, x, y, z;
    double pt, px, py, pz;
};

State operator+(const State& a, const State& b);

State operator*(const State& s, double h);

struct Particle {
    State s;
    std::deque<sf::Vector2<double>> trail;
    std::vector<HDR> hdr;
};

double evalH(double x, double y, double z, double pt, double px, double py,
             double pz, double a);

State getDerivative(const State& s);

State step(const State& s, double dt);
