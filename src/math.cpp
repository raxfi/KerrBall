#include <cmath>

#include "constants.hpp"

double sqr(double x) { return x * x; }

double schwarzschild_radius(double mass) {
    return 2 * globals::G * mass / sqr(globals::c);
}

double time_factor(double mass, double r) {
    return std::sqrt(1 - (schwarzschild_radius(mass) / r));
}
