#pragma once

#include <SFML/Graphics.hpp>
#include <cmath>

#include "config.hpp"
#include "constants.hpp"
#include "differential.hpp"
#include "math.hpp"

using blackhole::schwarzschildRadius;
using globals::max_r;

struct ImageState {
    double x_d;
    double y_d;
    double z_d;
    double x_r;
    double y_r;
    double z_r;
    unsigned int width;
    unsigned int height;
    double size;
    double dt;
    unsigned int frames;
};

Vec3 toCartesian(const State& s);

bool sphere(Vec3 p0, Vec3 p1, Vec3 center, double radius);

sf::Color skybox(const sf::Image& sky, double th, double ph,
                 double roll_deg = 0.0);

const sf::Image create_image(std::size_t goon, ImageState& state,
                             const sf::Image& skybox_img, config& cfg);
