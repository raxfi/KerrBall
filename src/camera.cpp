#include <algorithm>
#include <cmath>
#include <vector>

#include "constants.hpp"
#include "differential.hpp"
#include "math.hpp"

Vec3 look_at_angle(Vec3 pos, Vec3 target = {0.0, 0.0, 0.0}, double roll = 0.0) {
    double dx = target.x - pos.x;
    double dy = target.y - pos.y;
    double dz = target.z - pos.z;
    double yaw = std::atan2(dy, dx);
    double pitch = std::atan2(dz, std::hypot(dx, dy));
    return {yaw, pitch, roll};
}

std::vector<Particle> perspective_camera(double x, double y, double z,
                                         double fov_deg, int amount_y,
                                         int amount_z, double yaw = 0.0,
                                         double pitch = 0.0,
                                         double roll = 0.0) {
    std::vector<Particle> particles;
    if (amount_z <= 0 || amount_y <= 0)
        return particles;

    particles.reserve(static_cast<std::size_t>(amount_y) * amount_z);

    // 1. Kerr-Schild-Groessen einmalig an der Kameraposition berechnen
    const double a = blackhole::spin;
    double rho2 = x * x + y * y + z * z;
    double u = rho2 - a * a;
    double r2 = 0.5 * (u + std::sqrt(u * u + 4.0 * a * a * z * z));
    double r = std::sqrt(r2);

    double f = (2.0 * r2 * r) / (r2 * r2 + a * a * z * z);

    double inv_r2_a2 = 1.0 / (r2 + a * a);
    double lx = (r * x + a * y) * inv_r2_a2;
    double ly = (r * y - a * x) * inv_r2_a2;
    double lz = z / r;

    // 2. Kamera-Basis (unveraendert aus deinem alten Code)
    double cy = std::cos(yaw), sy_a = std::sin(yaw);
    double cp = std::cos(pitch), sp = std::sin(pitch);
    double cr = std::cos(roll), sr = std::sin(roll);

    double fx = cp * cy;
    double fy = cp * sy_a;
    double fz = sp;

    double r0x = sy_a, r0y = -cy, r0z = 0.0;
    double u0x = -sp * cy, u0y = -sp * sy_a, u0z = cp;

    double rx = cr * r0x + sr * u0x;
    double ry = cr * r0y + sr * u0y;
    double rz = cr * r0z + sr * u0z;

    double ux = -sr * r0x + cr * u0x;
    double uy = -sr * r0y + cr * u0y;
    double uz = -sr * r0z + cr * u0z;

    double half_w = std::tan((fov_deg * M_PI / 180.0) * 0.5);
    double half_h = half_w * (static_cast<double>(amount_z) / amount_y);

    // 3. Strahlen pro Pixel erzeugen
    for (int iy = 0; iy < amount_y; ++iy) {
        double sy = (amount_y == 1)
                        ? 0.0
                        : -half_w + (2.0 * half_w * iy) / (amount_y - 1);

        for (int iz = 0; iz < amount_z; ++iz) {
            double sz = (amount_z == 1)
                            ? 0.0
                            : -half_h + (2.0 * half_h * iz) / (amount_z - 1);

            double inv_len = 1.0 / std::sqrt(1.0 + sy * sy + sz * sz);

            // Normierte 3D-Strahlrichtung (kx, ky, kz)
            double kx = (fx + sy * rx - sz * ux) * inv_len;
            double ky = (fy + sy * ry - sz * uy) * inv_len;
            double kz = (fz + sy * rz - sz * uz) * inv_len;

            // Null-Bedingung g_uv k^u k^v = 0 nach kt aufloesen
            double k_dot_l = lx * kx + ly * ky + lz * kz;
            double A = f - 1.0;
            double B = 2.0 * f * k_dot_l;
            double C = 1.0 + f * k_dot_l * k_dot_l; // da kx^2+ky^2+kz^2 = 1

            double disc = std::max(0.0, B * B - 4.0 * A * C);

            // Positive root (kt > 0): crosses the horizon smoothly with finite
            // momentum
            double kt = (-B - std::sqrt(disc)) / (2.0 * A);

            // Umrechnung in kovarianten 4er-Impuls p_u = g_uv k^v
            double K = kt + k_dot_l;
            double pt = -kt + f * K;
            double px = kx + f * K * lx;
            double py = ky + f * K * ly;
            double pz = kz + f * K * lz;

            State s = {0.0, x, y, z, pt, px, py, pz};
            particles.push_back({s, {}, std::vector<RGBA>{}});
        }
    }

    return particles;
}
