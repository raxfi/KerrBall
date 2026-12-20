#pragma once

#include "differential.hpp"
#include <vector>

std::vector<Particle> orthographic_camera(double distance, double size_y,
                                          double size_z, int amount_y,
                                          int amount_z,
                                          double y_displacement = 0.0,
                                          double z_displacement = 0.0);

std::vector<Particle> perspective_camera(double distance, double fov_deg,
                                         int amount_y, int amount_z,
                                         double y_displacement = 0.0,
                                         double z_displacement = 0.0);
