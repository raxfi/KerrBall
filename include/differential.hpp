#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/System/Vector2.hpp>
#include <cmath>
#include <deque>

std::pair<double, double> cart2polar(sf::Vector2<double> pos);

struct State {
    double t, x, y, z;
    double pt, px, py, pz;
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

double evalH(double x, double y, double z, double pt, double px, double py,
             double pz, double a);

State getDerivative(const State& s);

State step(const State& s, double dt);
