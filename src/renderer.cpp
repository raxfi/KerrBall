#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>

#include "camera.hpp"
#include "config.hpp"
#include "constants.hpp"
#include "differential.hpp"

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

Vec3 toCartesian(const State& s) {
    return {s.r * std::sin(s.th) * std::cos(s.ph),
            s.r * std::sin(s.th) * std::sin(s.ph), s.r * std::cos(s.th)};
}

// This is basically lambda_obs/lambda_emit;
double getRedshiftParam(double R_obs, double R_emit) {
    return std::sqrt((1 - (blackhole::schwarzschildRadius / R_obs)) /
                     (1 - (blackhole::schwarzschildRadius / R_emit)));
}

struct RGB {
    uint8_t r, g, b;
};

RGB fakeRedshift(uint8_t r, uint8_t g, uint8_t b, float z) {
    if (std::isnan(z) || z <= -0.99f)
        return {0, 0, 0};

    float rf = r / 255.0f;
    float gf = g / 255.0f;
    float bf = b / 255.0f;

    float out_r, out_g, out_b;

    if (z >= 0.0f) {
        // REDSHIFT: B -> G -> R -> IR (black)
        float s = z;
        out_r = rf * std::exp(-s * 0.7f) +
                gf * (1.0f - std::exp(-s * 1.2f)) * std::exp(-s * 0.4f) +
                bf * (1.0f - std::exp(-s * 0.5f)) * std::exp(-s * 0.5f);

        out_g = gf * std::exp(-s * 1.4f) +
                bf * (1.0f - std::exp(-s * 1.5f)) * std::exp(-s * 0.9f);

        out_b = bf * std::exp(-s * 2.2f);
    } else {
        // BLUESHIFT: R -> G -> B -> UV (black)
        // Use -log(1 + z) so z = -0.5 behaves symmetrically to z = +1.0
        float s = -std::log(1.0f + z);
        out_b = bf * std::exp(-s * 0.7f) +
                gf * (1.0f - std::exp(-s * 1.2f)) * std::exp(-s * 0.4f) +
                rf * (1.0f - std::exp(-s * 0.5f)) * std::exp(-s * 0.5f);

        out_g = gf * std::exp(-s * 1.4f) +
                rf * (1.0f - std::exp(-s * 1.5f)) * std::exp(-s * 0.9f);

        out_r = rf * std::exp(-s * 2.2f);
    }

    // Brightness scaling: dims on redshift, brightens on blueshift (capped to
    // avoid blowing out)
    float brightness = std::clamp(1.0f / std::pow(1.0f + z, 1.0f), 0.0f, 3.0f);

    return {static_cast<uint8_t>(
                std::clamp(out_r * brightness * 255.0f, 0.0f, 255.0f)),
            static_cast<uint8_t>(
                std::clamp(out_g * brightness * 255.0f, 0.0f, 255.0f)),
            static_cast<uint8_t>(
                std::clamp(out_b * brightness * 255.0f, 0.0f, 255.0f))};
}

bool sphere(Vec3 p0, Vec3 p1, Vec3 center, double radius) {
    Vec3 d = {p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
    Vec3 f = {p0.x - center.x, p0.y - center.y, p0.z - center.z};

    double a = d.x * d.x + d.y * d.y + d.z * d.z;
    if (a == 0.0)
        return (f.x * f.x + f.y * f.y + f.z * f.z) < radius * radius;

    double b = 2.0 * (f.x * d.x + f.y * d.y + f.z * d.z);
    double c = (f.x * f.x + f.y * f.y + f.z * f.z) - radius * radius;

    double discriminant = b * b - 4.0 * a * c;
    if (discriminant < 0.0)
        return false;

    discriminant = std::sqrt(discriminant);
    double t1 = (-b - discriminant) / (2.0 * a);
    double t2 = (-b + discriminant) / (2.0 * a);

    return (t1 >= 0.0 && t1 <= 1.0) || (t2 >= 0.0 && t2 <= 1.0);
}

// phi = 0, I believe
bool accretion_disk(State p0, State p1, double r1, double r2,
                    double y_angle_rad = 0.1) {
    double nx = std::sin(y_angle_rad);
    double nz = std::cos(y_angle_rad);

    auto height_from_plane = [&](const State& s) {
        double st = std::sin(s.th);
        double x = s.r * st * std::cos(s.ph);
        double z = s.r * std::cos(s.th);
        return x * nx + z * nz;
    };

    double h0 = height_from_plane(p0);
    double h1 = height_from_plane(p1);

    if (h0 * h1 > 0.0)
        return false;

    double dh = h1 - h0;
    double t = (std::abs(dh) < 1e-12) ? 0.5 : (-h0 / dh);
    t = std::clamp(t, 0.0, 1.0);

    double r_cross = p0.r + t * (p1.r - p0.r);

    return r1 < r_cross && r_cross < r2;
}

// Warning: I gave this task to Gemini Neon, as it didn't interest me enough
sf::Color skybox(const sf::Image& sky, double th, double ph,
                 double roll_deg = 0.0) {
    auto [w, h] = sky.getSize();

    if (roll_deg != 0.0) {
        double roll = roll_deg * M_PI / 180.0;
        double x = std::sin(th) * std::cos(ph);
        double y = std::sin(th) * std::sin(ph);
        double z = std::cos(th);

        double ry = y * std::cos(roll) - z * std::sin(roll);
        double rz = y * std::sin(roll) + z * std::cos(roll);

        th = std::acos(std::clamp(rz, -1.0, 1.0));
        ph = std::atan2(ry, x);
    }

    double b = 0.5 * M_PI - th;
    double l = ph;

    constexpr double ra_ngp = 192.8595 * M_PI / 180.0;
    constexpr double dec_ngp = 27.1283 * M_PI / 180.0;
    constexpr double l_ncp = 122.9320 * M_PI / 180.0;

    double sin_b = std::sin(b), cos_b = std::cos(b);
    double sin_d = std::sin(dec_ngp), cos_d = std::cos(dec_ngp);
    double dl = l_ncp - l;

    double sin_dec = sin_b * sin_d + cos_b * cos_d * std::cos(dl);
    double dec = std::asin(std::clamp(sin_dec, -1.0, 1.0));

    double y_ra = cos_b * std::sin(dl);
    double x_ra = sin_b * cos_d - cos_b * sin_d * std::cos(dl);
    double ra = ra_ngp + std::atan2(y_ra, x_ra);

    double u = std::fmod(0.5 - ra / (2.0 * M_PI), 1.0);
    if (u < 0.0)
        u += 1.0;

    double v = std::clamp(0.5 - dec / M_PI, 0.0, 1.0);

    double fx = u * w;
    double fy = v * (h - 1);

    unsigned int px0 = static_cast<unsigned int>(fx) % w;
    unsigned int px1 = (px0 + 1) % w;
    unsigned int py0 = static_cast<unsigned int>(fy);
    unsigned int py1 = std::min(py0 + 1, h - 1);

    double tx = fx - std::floor(fx);
    double ty = fy - std::floor(fy);

    sf::Color c00 = sky.getPixel({px0, py0});
    sf::Color c10 = sky.getPixel({px1, py0});
    sf::Color c01 = sky.getPixel({px0, py1});
    sf::Color c11 = sky.getPixel({px1, py1});

    auto lerp_channel = [&](std::uint8_t a, std::uint8_t b, std::uint8_t c,
                            std::uint8_t d) -> std::uint8_t {
        double top = a + tx * (b - a);
        double bot = c + tx * (d - c);
        return static_cast<std::uint8_t>(top + ty * (bot - top));
    };

    return {lerp_channel(c00.r, c10.r, c01.r, c11.r),
            lerp_channel(c00.g, c10.g, c01.g, c11.g),
            lerp_channel(c00.b, c10.b, c01.b, c11.b)};
}

const sf::Image create_image(std::size_t goon, ImageState& state,
                             const sf::Image& skybox_img, config& cfg) {
    double x_displacement = state.x_d;
    double y_displacement = state.y_d;
    double z_displacement = state.z_d;

    double r_cam = std::hypot(x_displacement, y_displacement, z_displacement);

    auto [x_ang, y_ang, z_ang] =
        cfg.look_at_center
            ? look_at_angle({x_displacement, y_displacement, z_displacement},
                            {0, 0, 0}, state.z_r)
            : Vec3{state.x_r, state.y_r, state.z_r};

    sf::Image image({state.width, state.height}, sf::Color::Black);

    // std::vector<Particle> particles = particle_plane(
    //     -25, state.size, state.size * state.height / state.width,
    //     state.width, state.height, y_displacement, z_displacement);

    std::vector<Particle> particles =
        perspective_camera(x_displacement, y_displacement, z_displacement, 50,
                           state.width, state.height, x_ang, y_ang, z_ang);

    double dt = state.dt;

#pragma omp parallel for schedule(dynamic)
    for (std::ptrdiff_t i = 0;
         i < static_cast<std::ptrdiff_t>(particles.size()); ++i) {
        Particle& p = particles[i];
        State& s = p.s;

        for (int lol = 0; lol < 160000; lol++) {
            double sin_th = std::abs(std::sin(s.th));
            double dt =
                std::clamp(state.dt * (s.r - schwarzschildRadius), 0.001, 0.3);
            if (sin_th < 0.05) {
                dt = std::min(dt, std::max(state.dt * sin_th, 0.00002));
            }
            State prev_state = s;
            s = step(s, dt);
            if (s.th < 0.0) {
                s.th = -s.th;
                s.vth = -s.vth;
                s.ph += M_PI;
            } else if (s.th > M_PI) {
                s.th = 2.0 * M_PI - s.th;
                s.vth = -s.vth;
                s.ph += M_PI;
            }
            if (s.r <= schwarzschildRadius * 1.05) {
                p.color = sf::Color::Black;
                break;
            }

            if (s.r >= max_r) {
                if (cfg.bg == Background::Black) {
                    p.color = sf::Color::Black;
                } else {
                    p.color = skybox(skybox_img, s.th - state.y_d, s.ph - 0.6);
                    if (cfg.redshift) {
                        double z = getRedshiftParam(r_cam, 100000.0) - 1;
                        RGB newRGB =
                            fakeRedshift(p.color.r, p.color.g, p.color.b, z);
                        p.color = sf::Color(newRGB.r, newRGB.g, newRGB.b);
                    }
                }
                break;
            }
            if (cfg.accretionDisk &&
                accretion_disk(s, prev_state, cfg.accretionDiskInnerRadius,
                               cfg.accretionDiskOuterRadius, 0)) {

                if (cfg.redshift) {
                    double z = getRedshiftParam(r_cam, s.r) - 1;

                    RGB newRGB = fakeRedshift(242, 28, 0, z);

                    p.color = sf::Color(newRGB.r, newRGB.g, newRGB.b);
                } else {
                    p.color = sf::Color(242, 28, 0);
                }
                break;
            }
        }

        if (i % 1000 == 0) {
            std::cout << goon + 1 << "/" << state.frames << ": "
                      << static_cast<double>(i) / particles.size() * 100.0
                      << "%" << std::endl;
        }
    }

    for (std::size_t i = 0; i < particles.size(); i++) {
        Particle& p = particles[i];
        image.setPixel({static_cast<unsigned int>(i / state.height),
                        static_cast<unsigned int>(i % state.height)},
                       p.color);
    }
    return image;
}
