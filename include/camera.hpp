#pragma once

#include <vector>

#include "differential.hpp"
#include "math.hpp"

std::vector<Particle> orthographic_camera(double distance, double size_y,
                                          double size_z, int amount_y,
                                          int amount_z,
                                          double y_displacement = 0.0,
                                          double z_displacement = 0.0);

Vec3 look_at_angle(Vec3 pos, Vec3 target = {0.0, 0.0, 0.0}, double roll = 0.0);

std::vector<Particle> perspective_camera(double x, double y, double z,
                                         double fov_deg, int amount_y,
                                         int amount_z, double yaw = 0.0,
                                         double pitch = 0.0, double roll = 0.0);
