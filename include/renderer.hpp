#pragma once

#include <SFML/Graphics.hpp>
#include <cmath>

#include "constants.hpp"
#include "differential.hpp"

using blackhole::schwarzschildRadius;
using globals::max_r;

struct ImageState {
    double y_d;
    double z_d;
    unsigned int width;
    unsigned int height;
    double size;
    double dt;
    unsigned int frames;
};

struct Vec3 {
    double x, y, z;
};

Vec3 toCartesian(const State& s);

bool sphere(Vec3 p0, Vec3 p1, Vec3 center, double radius);

sf::Color skybox(const sf::Image& sky, double th, double ph,
                 double roll_deg = 0.0);

const sf::Image create_image(std::size_t goon, ImageState& state);
