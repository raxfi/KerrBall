#include <algorithm>
#include <cmath>
#include <vector>

#include "constants.hpp"
#include "differential.hpp"

using blackhole::schwarzschildRadius;
using globals::c;

std::vector<Particle> orthographic_camera(double distance, double size_y,
                                          double size_z, int amount_y,
                                          int amount_z,
                                          double y_displacement = 0.0,
                                          double z_displacement = 0.0) {
    std::vector<Particle> particles;
    if (amount_z <= 0 || amount_y <= 0)
        return particles;

    particles.reserve(static_cast<std::size_t>(amount_y) * amount_z);

    for (int iy = 0; iy < amount_y; ++iy) {
        double y =
            ((amount_y == 1) ? 0.0
                             : -size_y / 2.0 + (size_y * iy) / (amount_y - 1)) +
            y_displacement;

        for (int iz = 0; iz < amount_z; ++iz) {
            double z = ((amount_z == 1)
                            ? 0.0
                            : -size_z / 2.0 + (size_z * iz) / (amount_z - 1)) +
                       z_displacement;

            double x = distance;
            double pos_t = 0.0;
            double pos_r = std::sqrt(x * x + y * y + z * z);
            double pos_th = std::acos(std::clamp(z / pos_r, -1.0, 1.0));
            double pos_ph = std::atan2(y, x);

            double f = 1.0 - schwarzschildRadius / pos_r;
            double sin_th = std::sin(pos_th);
            double cos_th = std::cos(pos_th);
            double sin_ph = std::sin(pos_ph);
            double cos_ph = std::cos(pos_ph);

            double vel_r = c * std::sqrt(f) * sin_th * cos_ph;
            double vel_th = (c * cos_th * cos_ph) / pos_r;
            double vel_ph = (-c * sin_ph) / (pos_r * sin_th);
            double vel_t =
                get_init_time_vel(f, vel_r, pos_r, vel_th, pos_th, vel_ph);

            State s = {pos_t, pos_r, pos_th, pos_ph,
                       vel_t, vel_r, vel_th, vel_ph};
            particles.push_back({s, {}, sf::Color::Black});
        }
    }

    return particles;
}

std::vector<Particle> perspective_camera(double distance, double fov_deg,
                                         int amount_y, int amount_z,
                                         double y_displacement = 0.0,
                                         double z_displacement = 0.0) {
    std::vector<Particle> particles;
    if (amount_z <= 0 || amount_y <= 0)
        return particles;

    particles.reserve(static_cast<std::size_t>(amount_y) * amount_z);

    double x = distance;
    double y = y_displacement;
    double z = z_displacement;

    double pos_t = 0.0;
    double pos_r = std::sqrt(x * x + y * y + z * z);
    double pos_th = std::acos(std::clamp(z / pos_r, -1.0, 1.0));
    double pos_ph = std::atan2(y, x);

    double f = 1.0 - schwarzschildRadius / pos_r;
    double sqrt_f = std::sqrt(f);
    double sin_th = std::sin(pos_th);
    double cos_th = std::cos(pos_th);
    double sin_ph = std::sin(pos_ph);
    double cos_ph = std::cos(pos_ph);

    double half_w = std::tan((fov_deg * M_PI / 180.0) * 0.5);
    double half_h = half_w * (static_cast<double>(amount_z) / amount_y);

    for (int iy = 0; iy < amount_y; ++iy) {
        double sy = (amount_y == 1)
                        ? 0.0
                        : -half_w + (2.0 * half_w * iy) / (amount_y - 1);

        for (int iz = 0; iz < amount_z; ++iz) {
            double sz = (amount_z == 1)
                            ? 0.0
                            : -half_h + (2.0 * half_h * iz) / (amount_z - 1);

            double inv_len = 1.0 / std::sqrt(1.0 + sy * sy + sz * sz);
            double dx = inv_len;
            double dy = sy * inv_len;
            double dz = sz * inv_len;

            double d_r =
                dx * sin_th * cos_ph + dy * sin_th * sin_ph + dz * cos_th;
            double d_th =
                dx * cos_th * cos_ph + dy * cos_th * sin_ph - dz * sin_th;
            double d_ph = -dx * sin_ph + dy * cos_ph;

            double vel_r = c * sqrt_f * d_r;
            double vel_th = (c * d_th) / pos_r;
            double vel_ph = (c * d_ph) / (pos_r * std::max(sin_th, 1e-8));
            double vel_t =
                get_init_time_vel(f, vel_r, pos_r, vel_th, pos_th, vel_ph);

            State s = {pos_t, pos_r, pos_th, pos_ph,
                       vel_t, vel_r, vel_th, vel_ph};
            particles.push_back({s, {}, sf::Color::Black});
        }
    }

    return particles;
}
