#pragma once

double sqr(double x);
double schwarzschild_radius(double mass);
double time_factor(double mass, double r);

struct Vec3 {
    double x, y, z;
};

struct Spherical {
    double r, th, ph;
};
