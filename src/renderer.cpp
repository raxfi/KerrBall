#include <SFML/Graphics.hpp>
#include <SFML/Graphics/Texture.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <experimental/filesystem>
#include <iostream>

#include "FastNoiseLite.h"
#include "camera.hpp"
#include "config.hpp"
#include "constants.hpp"
#include "differential.hpp"
#include "graphics.hpp"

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

// This is basically lambda_obs/lambda_emit;
double getRedshiftParam(double R_obs, double R_emit) {
    return std::sqrt((1 - (blackhole::schwarzschildRadius / R_obs)) /
                     (1 - (blackhole::schwarzschildRadius / R_emit)));
}

double keplerianRedshiftParam(double R_obs, double z_obs, double R_emit,
                              double neg_gtt_obs, double b_ray,
                              double s = 1.0) {
    if (neg_gtt_obs <= 0.0)
        return 0.0;

    double M = blackhole::mass;
    double a = blackhole::spin;
    double sqrtM = std::sqrt(M);

    double angularVel =
        s * sqrtM / (std::pow(R_emit, 3.0 / 2.0) + s * a * sqrtM);

    double sqrtMr3 = sqrtM / std::sqrt(R_emit * R_emit * R_emit);
    double ut_emit_denom_sq = 1 - 3 * M / R_emit + 2 * s * a * sqrtMr3;
    if (ut_emit_denom_sq <= 0.0)
        return 0.0;

    double ut_emit = (1 + s * a * sqrtMr3) / std::sqrt(ut_emit_denom_sq);

    double doppler = 1.0 + angularVel * b_ray;
    if (doppler <= 0.0)
        return 0.0;

    double g_inv = std::sqrt(neg_gtt_obs) * ut_emit * doppler;

    return 1 / g_inv;
}

HDR redshift(const HDR& c, float g) {
    if (g <= 0.0f)
        return {0.0f, 0.0f, 0.0f};

    auto sampleSpectrum = [&](float lambda) -> float {
        if (lambda <= 360.0f || lambda >= 720.0f)
            return 0.0f;
        if (lambda < 450.0f) {
            return c.b * ((lambda - 360.0f) / 90.0f);
        }
        if (lambda < 540.0f) {
            float t = (lambda - 450.0f) / 90.0f;
            return c.b + t * (c.g - c.b);
        }
        if (lambda < 630.0f) {
            float t = (lambda - 540.0f) / 90.0f;
            return c.g + t * (c.r - c.g);
        }
        return c.r * ((720.0f - lambda) / 90.0f);
    };

    float r = sampleSpectrum(630.0f * g);
    float g_ch = sampleSpectrum(540.0f * g);
    float b = sampleSpectrum(450.0f * g);

    // Relativistic beaming
    float g2 = g * g;
    float beaming = g2 * g2;

    return {r * beaming, g_ch * beaming, b * beaming};
}

// After Shakura-Sunyaev
double radialTemp(double r, double r_in, double t_max = 6500.0) {
    if (r <= r_in)
        return 0.0;

    double u = r_in / r;
    double sqrt_u = std::sqrt(u);

    double factor = std::sqrt(u * std::sqrt(u * (1.0 - sqrt_u)));
    return (t_max / 0.488) * factor;
}

// Tanner Helland's blackbody approximation (valid for 1,000 K - 40,000 K)
RGB kelvinToRGB(double kelvin) {
    double temp = std::clamp(kelvin, 1000.0, 40000.0) / 100.0;
    double r, g, b;

    if (temp <= 66.0) {
        r = 255.0;
        g = 99.4708025861 * std::log(temp) - 161.1195681661;
        b = (temp <= 19.0)
                ? 0.0
                : 138.5177312231 * std::log(temp - 10.0) - 305.0447927307;
    } else {
        r = 329.698727446 * std::pow(temp - 60.0, -0.1332047592);
        g = 288.1221695283 * std::pow(temp - 60.0, -0.0755148492);
        b = 255.0;
    }

    return {static_cast<uint8_t>(std::clamp(r, 0.0, 255.0)),
            static_cast<uint8_t>(std::clamp(g, 0.0, 255.0)),
            static_cast<uint8_t>(std::clamp(b, 0.0, 255.0))};
}

// Imma use the gamma=2.2 approximation
HDR shadeDisk(double T, double T_ref = 3500.0) {
    if (T <= 0.0)
        return {0.0f, 0.0f, 0.0f};

    RGB base = kelvinToRGB(T);

    float r = std::pow(base.r / 255.0f, 2.2f);
    float g = std::pow(base.g / 255.0f, 2.2f);
    float b = std::pow(base.b / 255.0f, 2.2f);

    // Stefan-Boltzmann
    float intensity = std::pow(static_cast<float>(T / T_ref), 4.0f);

    return {r * intensity, g * intensity, b * intensity};
}

inline std::uint8_t linear2sRGBByte(float x, float exposure = 1.3f) {
    x = std::max(0.0f, x) * exposure;

    float mapped = x / (1.0f + x);

    float srgb = (mapped <= 0.0031308f)
                     ? 12.92f * mapped
                     : 1.055f * std::pow(mapped, 1.0f / 2.4f) - 0.055f;

    srgb = std::clamp(srgb, 0.0f, 1.0f);
    return static_cast<std::uint8_t>(srgb * 255.0f + 0.5f);
}

RGB hdr2sRGB(const HDR& hdr, float exposure = 1.0f) {
    return {linear2sRGBByte(hdr.r, exposure), linear2sRGBByte(hdr.g, exposure),
            linear2sRGBByte(hdr.b, exposure)};
}

float smootherstep(float edge0, float edge1, float x) {
    float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float sampleDiskLayer(const FastNoiseLite& noise, float rn, float basePhi,
                      float diffOmega, float phase, float spiralTwist) {
    float shearedPhi =
        basePhi - diffOmega * (phase - 0.5f) * 4.0f - spiralTwist / rn;

    float angularScale = 2.0f;
    float radialScale = 1.2f;

    float nx = std::cos(shearedPhi) * angularScale;
    float ny = std::sin(shearedPhi) * angularScale;
    float nz = rn * radialScale;

    return noise.GetNoise(nx, ny, nz) * 0.5f + 0.5f;
}

float diskNoise(const FastNoiseLite& noise, float r, float phi, float time,
                float r_s, config& cfg) {
    float rn = r / r_s;

    float speed = 50.0f;
    float omega = speed * std::sqrt(1.0f / (rn * rn * rn));

    float midRn =
        0.5f * (cfg.accretionDiskInnerRadius + cfg.accretionDiskOuterRadius) /
        r_s;
    float baseOmega = speed * std::sqrt(1.0f / (midRn * midRn * midRn));
    float diffOmega = omega - baseOmega;

    float basePhi = phi - baseOmega * time;

    float period = 3.0f;
    float phase1 = std::fmod(time / period, 1.0f);
    float phase2 = std::fmod(time / period + 0.5f, 1.0f);

    float weight1 = 1.0f - std::abs(2.0f * phase1 - 1.0f);
    float weight2 = 1.0f - weight1;

    float spiralTwist = 12.0f;
    float n1 =
        sampleDiskLayer(noise, rn, basePhi, diffOmega, phase1, spiralTwist);
    float n2 =
        sampleDiskLayer(noise, rn, basePhi, diffOmega, phase2, spiralTwist);

    float n = n1 * weight1 + n2 * weight2;

    float innerFade = smootherstep(cfg.accretionDiskInnerRadius,
                                   cfg.accretionDiskInnerRadius + 3.0, r);
    float outerFade = 1.0f - smootherstep(cfg.accretionDiskOuterRadius - 3.0,
                                          cfg.accretionDiskOuterRadius, r);

    return n * innerFade * outerFade;
}

double accretion_disk_cross(const State& p0, const State& p1,
                            double y_angle_rad = 0.0) {
    double nx = std::sin(y_angle_rad);
    double nz = std::cos(y_angle_rad);

    double h0 = p0.x * nx + p0.z * nz;
    double h1 = p1.x * nx + p1.z * nz;

    if (h0 * h1 > 0.0)
        return 0.0;

    double dh = h1 - h0;
    double t = (std::abs(dh) < 1e-12) ? 0.5 : (-h0 / dh);
    t = std::clamp(t, 0.0, 1.0);

    double x_cross = p0.x + t * (p1.x - p0.x);
    double y_cross = p0.y + t * (p1.y - p0.y);
    double z_cross = p0.z + t * (p1.z - p0.z);

    const double a = blackhole::spin;
    double rho2 = x_cross * x_cross + y_cross * y_cross + z_cross * z_cross;
    double u = rho2 - a * a;
    double r2 = 0.5 * (u + std::sqrt(u * u + 4.0 * a * a * z_cross * z_cross));

    return std::sqrt(r2);
}

inline float srgbByteToLinear(std::uint8_t c) {
    static const std::array<float, 256> lut = [] {
        std::array<float, 256> table{};
        for (int i = 0; i < 256; ++i) {
            float s = i / 255.0f;
            table[i] = (s <= 0.04045f) ? (s / 12.92f)
                                       : std::pow((s + 0.055f) / 1.055f, 2.4f);
        }
        return table;
    }();
    return lut[c];
}

// Warning: I gave this task to Gemini Neon, as it didn't interest me enough
HDR skybox(const sf::Image& sky, double th, double ph, double roll_deg = 0.0,
           float intensity = 1.0f) {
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
                            std::uint8_t d) -> float {
        float fa = srgbByteToLinear(a);
        float fb = srgbByteToLinear(b);
        float fc = srgbByteToLinear(c);
        float fd = srgbByteToLinear(d);

        float ftx = static_cast<float>(tx);
        float fty = static_cast<float>(ty);

        float top = fa + ftx * (fb - fa);
        float bot = fc + ftx * (fd - fc);
        return (top + fty * (bot - top)) * intensity;
    };

    return {lerp_channel(c00.r, c10.r, c01.r, c11.r),
            lerp_channel(c00.g, c10.g, c01.g, c11.g),
            lerp_channel(c00.b, c10.b, c01.b, c11.b)};
}

inline const double distance(State& s) { return std::hypot(s.x, s.y, s.z); }

inline const double getR(double x, double y, double z) {
    const double a = blackhole::spin;
    double rho2 = x * x + y * y + z * z;
    double u = rho2 - a * a;
    return std::sqrt(0.5 * (u + std::sqrt(u * u + 4.0 * a * a * z * z)));
}

const sf::Image create_image(std::size_t frame, ImageState& state,
                             const sf::Image& skybox_img, config& cfg) {
    double x_displacement = state.x_d;
    double y_displacement = state.y_d;
    double z_displacement = state.z_d;

    FastNoiseLite noise(1337);
    noise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    noise.SetFractalType(FastNoiseLite::FractalType_FBm);
    noise.SetFractalOctaves(5);
    noise.SetFrequency(1.0f);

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

    const double M = blackhole::mass;
    const double a = blackhole::spin;
    const double disc = M * M - a * a;
    const double r_horizon = (disc >= 0.0) ? (M + std::sqrt(disc)) : 0.0;

    double r_plus =
        blackhole::mass + std::sqrt(blackhole::mass * blackhole::mass -
                                    blackhole::spin * blackhole::spin);
    const double r_stop = r_plus * 1.01;

    const double r_obs = getR(state.x_d, state.y_d, state.z_d);
    const double neg_gtt =
        1 - (2 * blackhole::mass * std::pow(r_obs, 3)) /
                (std::pow(r_obs, 4) + a * a * state.z_d * state.z_d);

#pragma omp parallel for schedule(dynamic)
    for (std::ptrdiff_t i = 0;
         i < static_cast<std::ptrdiff_t>(particles.size()); ++i) {
        Particle& p = particles[i];
        State& s = p.s;

        double rho2 = s.x * s.x + s.y * s.y + s.z * s.z;
        double u = rho2 - a * a;
        double r =
            std::sqrt(0.5 * (u + std::sqrt(u * u + 4.0 * a * a * s.z * s.z)));

        double b_ray = (s.x * s.py - s.y * s.px) / (-s.pt);

        for (int lol = 0; lol < 160000; lol++) {

            double dt =
                std::clamp(state.dt * (r - schwarzschildRadius), 0.001, 1.0);
            State prev_state = s;

            s = step(s, dt);

            rho2 = s.x * s.x + s.y * s.y + s.z * s.z;
            u = rho2 - a * a;
            r = std::sqrt(0.5 *
                          (u + std::sqrt(u * u + 4.0 * a * a * s.z * s.z)));

            if (r <= r_stop) {
                p.hdr.push_back(HDR{0, 0, 0});
                break;
            }

            const double H =
                evalH(s.x, s.y, s.z, s.pt, s.px, s.py, s.pz, blackhole::spin);
            if (H > blackhole::max_H)
                blackhole::max_H = H;

            if (r >= max_r) {
                if (cfg.bg == Background::Black) {
                    p.hdr.push_back(HDR{0, 0, 0});
                } else {
                    // const double dist = distance(s);
                    // const double th = std::acos(s.z / dist);
                    // const double ph = std::atan2(s.y, s.x);

                    const double dist = distance(s);
                    const double th = std::acos(s.x / dist);
                    const double ph = std::atan2(s.y, -s.z);

                    HDR hdr = skybox(skybox_img, th, ph);
                    if (cfg.redshift) {
                        double z = getRedshiftParam(r_cam, 100000.0) - 1;
                        HDR newHDR = redshift(hdr, 1 / (z + 1));
                        p.hdr.push_back(newHDR);
                    } else {
                        p.hdr.push_back(hdr);
                    }
                }
                break;
            }

            double r_cross = accretion_disk_cross(s, prev_state, 0);
            if (cfg.accretionDisk && cfg.accretionDiskInnerRadius < r_cross &&
                r_cross < cfg.accretionDiskOuterRadius) {
                double temp = radialTemp(r_cross, cfg.accretionDiskInnerRadius);
                // RGB col = kelvinToRGB(temp);
                // HDR diskHDR = shadeDisk(temp);
                // RGB col = hdr2sRGB(diskHDR);

                const double ph = std::atan2(s.y, s.x);

                if (cfg.redshift) {
                    const double g = keplerianRedshiftParam(
                        r_obs, state.z_d, r_cross, neg_gtt, b_ray);
                    const double temp_obs = temp * g;

                    float alpha =
                        2.0f *
                        diskNoise(noise, r_cross, ph,
                                  static_cast<float>(frame) / state.frames,
                                  blackhole::schwarzschildRadius, cfg);

                    // std::cout << "alpha = " << alpha << std::endl;
                    HDR diskHDR = shadeDisk(temp_obs * alpha);
                    p.hdr.push_back(diskHDR);
                } else {
                    float alpha =
                        2.0f *
                        diskNoise(noise, r_cross, ph,
                                  static_cast<float>(frame) / state.frames,
                                  blackhole::schwarzschildRadius, cfg);

                    HDR diskHDR = shadeDisk(temp * alpha);
                    p.hdr.push_back(diskHDR);
                }
                break;
            }
        }

        if (i % 10000 == 0) {
            std::cout << frame + 1 << "/" << state.frames << ": "
                      << static_cast<double>(i) / particles.size() * 100.0
                      << "%" << std::endl;
        }
    }

    for (std::size_t i = 0; i < particles.size(); i++) {
        Particle& p = particles[i];

        HDR hdr_sum{0, 0, 0};
        for (HDR hdr : p.hdr) {
            hdr_sum = hdr;
        }

        RGB c_sum = hdr2sRGB(hdr_sum);

        image.setPixel({static_cast<unsigned int>(i / state.height),
                        static_cast<unsigned int>(i % state.height)},
                       {c_sum.r, c_sum.g, c_sum.b});
    }
    return image;
}
