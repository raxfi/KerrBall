#include <SFML/Graphics.hpp>
#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Vector2.hpp>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>

#include "config.hpp"
#include "constants.hpp"
#include "renderer.hpp"

using globals::c;
using globals::G;

double schwarzschild_metric(double M, double r, double theta,
                            unsigned int index) {
    if (index == 0) {
        return 1 - (2 * G * M) / (c * c * r);
    } else if (index == 1) {
        return -1 / (1 - (2 * G * M) / (c * c * r));
    } else if (index == 2) {
        return -r * r;
    } else if (index == 3) {
        return -r * r * std::sin(theta) * std::sin(theta);
    } else
        std::cout << "Unexpected index in schwarzschild_metric()! Aborting..."
                  << std::endl;
    exit(1);
}

std::string random_string(std::size_t length = 8) {
    static constexpr char chars[] =
        "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<std::size_t> dist(0, sizeof(chars) - 2);

    std::string result;
    result.reserve(length);
    for (std::size_t i = 0; i < length; ++i) {
        result += chars[dist(rng)];
    }
    return result;
}

sf::Image add_label(const sf::Image& img, const sf::Font& font,
                    const sf::String& label, unsigned int size = 12,
                    float margin = 16.f) {
    sf::RenderTexture rt(img.getSize());

    sf::Texture tex(img);
    sf::Sprite sprite(tex);

    sf::Text text(font);
    text.setString(label);
    text.setCharacterSize(size); // in pixels
    text.setFillColor(sf::Color::White);

    text.setOrigin(text.getLocalBounds().position);
    text.setPosition({margin, margin});

    rt.clear(sf::Color::Black);
    rt.draw(sprite);
    rt.draw(text);
    rt.display();

    return rt.getTexture().copyToImage();
}

sf::Image add_watermark(
    const sf::Image& img, const sf::Font& font, unsigned int size = 14,
    float margin = 12.f, std::uint8_t alpha = 80,
    const sf::String& label = "KerrBall v0.2, @raxfi, 2026, MIT License") {
    sf::RenderTexture rt(img.getSize());

    sf::Texture tex(img);
    sf::Sprite sprite(tex);

    sf::Text text(font, label, size);
    text.setFillColor(sf::Color(255, 255, 255, alpha));

    const sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin(bounds.position + bounds.size);

    const sf::Vector2f imgSize(img.getSize());
    text.setPosition({imgSize.x - margin, imgSize.y - margin});

    rt.clear(sf::Color::Transparent);
    rt.draw(sprite);
    rt.draw(text);
    rt.display();

    return rt.getTexture().copyToImage();
}

int video(config& cfg, const sf::Image& skybox_img, const sf::Font& font) {
    const unsigned int width = cfg.width;
    const unsigned int height = cfg.height;

    sf::Image image({width, height}, sf::Color::Black);

    float framerate = cfg.fps;

    std::filesystem::create_directories("output");
    std::string filename = "output/blackhole_video.mp4";

    std::stringstream ss;
    ss << "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s " << width
       << "x" << height << " -r " << framerate
       << " -i - -c:v libx264 -pix_fmt yuv420p " << filename;

#ifdef _WIN32
    FILE* ffmpeg = _popen(ss.str().c_str(), "wb");
#else
    FILE* ffmpeg = popen(ss.str().c_str(), "w");
#endif
    if (!ffmpeg)
        return 1;

    float length = cfg.length_s; // s
    double vel_x = cfg.cam_vel.x;
    double vel_y = cfg.cam_vel.y;
    double vel_z = cfg.cam_vel.z;

    double vel_rx = cfg.cam_angular_vel.x;
    double vel_ry = cfg.cam_angular_vel.y;
    double vel_rz = cfg.cam_angular_vel.z;

    unsigned int frames = framerate * length;

    double x_displacement = cfg.cam_pos.x;
    double y_displacement = cfg.cam_pos.y;
    double z_displacement = cfg.cam_pos.z;

    double x_ang_d = cfg.cam_dir.x;
    double y_ang_d = cfg.cam_dir.y;
    double z_ang_d = cfg.cam_dir.z;

    double dt_vid = 1 / framerate;
    for (std::size_t goon = 0; goon < framerate * length; goon++) {
        ImageState s = {x_displacement, y_displacement, z_displacement,
                        x_ang_d,        y_ang_d,        z_ang_d,
                        width,          height,         50,
                        0.05,           frames};

        image = create_image(goon, s, skybox_img, cfg);

        double r_raw = std::hypot(s.x_d, s.y_d, s.z_d);   // in units of M
        double dist_rs = r_raw / (2.0 * blackhole::mass); // in units of r_s
        double tf =
            time_factor(blackhole::mass, r_raw); // pass r_raw, not dist_rs

        // image = add_label(image, font, "a = " +
        // std::to_string(blackhole::spin),
        //                   s.height / 20, static_cast<float>(s.height)
        //                   / 50.f);
        image = add_watermark(image, font, s.height / 40,
                              static_cast<float>(s.height) / 60.f);
        fwrite(image.getPixelsPtr(), 1, width * height * 4, ffmpeg);

        x_displacement += vel_x * dt_vid;
        y_displacement += vel_y * dt_vid;
        z_displacement += vel_z * dt_vid;

        x_ang_d += vel_rx * dt_vid;
        y_ang_d += vel_ry * dt_vid;
        z_ang_d += vel_rz * dt_vid;
    }

#ifdef _WIN32
    _pclose(ffmpeg);
#else
    pclose(ffmpeg);
#endif

    // std::string rclone_cmd = "rclone copy " + filename + " remote:
    // --progress"; std::system(rclone_cmd.c_str());

    return 0;
}

int video1(config& cfg, const sf::Image& skybox_img, const sf::Font& font) {
    const unsigned int width = cfg.width;
    const unsigned int height = cfg.height;

    sf::Image image({width, height}, sf::Color::Black);

    float framerate = cfg.fps;

    std::filesystem::create_directories("output");
    std::string filename = "output/blackhole_video.mp4";

    std::stringstream ss;
    ss << "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s " << width
       << "x" << height << " -r " << framerate
       << " -i - -c:v libx264 -pix_fmt yuv420p " << filename;

#ifdef _WIN32
    FILE* ffmpeg = _popen(ss.str().c_str(), "wb");
#else
    FILE* ffmpeg = popen(ss.str().c_str(), "w");
#endif
    if (!ffmpeg)
        return 1;

    float length = cfg.length_s; // s
    double vel_x = cfg.cam_vel.x;
    double vel_y = cfg.cam_vel.y;
    double vel_z = cfg.cam_vel.z;

    double vel_rx = cfg.cam_angular_vel.x;
    double vel_ry = cfg.cam_angular_vel.y;
    double vel_rz = cfg.cam_angular_vel.z;

    unsigned int frames = framerate * length;

    double x_displacement = cfg.cam_pos.x;
    double y_displacement = cfg.cam_pos.y;
    double z_displacement = cfg.cam_pos.z;

    double x_ang_d = cfg.cam_dir.x;
    double y_ang_d = cfg.cam_dir.y;
    double z_ang_d = cfg.cam_dir.z;

    const double wait_s = 0.5;
    const double duration = 5.0;

    const double max_spin = 0.998;
    const std::size_t wait_frames =
        static_cast<std::size_t>(wait_s * framerate);
    const std::size_t anim_frames =
        static_cast<std::size_t>(duration * framerate);
    blackhole::spin = 0.0;

    double dt_vid = 1 / framerate;
    for (std::size_t frame = 0; frame < framerate * (wait_s + duration);
         frame++) {

        if (frame < wait_frames) {
            blackhole::spin = 0.0;
        } else if (anim_frames > 0) {
            double progress = static_cast<double>(frame - wait_frames + 1) /
                              static_cast<double>(anim_frames);
            blackhole::spin = std::min(max_spin, progress * max_spin);
        } else {
            blackhole::spin = max_spin;
        }

        ImageState s = {x_displacement,
                        y_displacement,
                        z_displacement,
                        x_ang_d,
                        y_ang_d,
                        z_ang_d,
                        width,
                        height,
                        50,
                        0.05,
                        static_cast<unsigned int>(wait_frames + anim_frames)};

        image = create_image(frame, s, skybox_img, cfg);

        std::ostringstream label;
        label << "a = " << std::fixed << std::setprecision(2)
              << blackhole::spin;
        image = add_label(image, font, label.str(), s.height / 20,
                          static_cast<float>(s.height) / 50.f);
        image = add_watermark(image, font, s.height / 40,
                              static_cast<float>(s.height) / 60.f);
        fwrite(image.getPixelsPtr(), 1, width * height * 4, ffmpeg);

        x_displacement += vel_x * dt_vid;
        y_displacement += vel_y * dt_vid;
        z_displacement += vel_z * dt_vid;

        x_ang_d += vel_rx * dt_vid;
        y_ang_d += vel_ry * dt_vid;
        z_ang_d += vel_rz * dt_vid;
    }

#ifdef _WIN32
    _pclose(ffmpeg);
#else
    pclose(ffmpeg);
#endif

    std::string rclone_cmd = "rclone copy " + filename + " remote: --progress";
    std::system(rclone_cmd.c_str());

    return 0;
}

int video2(config& cfg, const sf::Image& skybox_img, const sf::Font& font) {
    const unsigned int width = cfg.width;
    const unsigned int height = cfg.height;

    sf::Image image({width, height}, sf::Color::Black);

    float framerate = cfg.fps;

    std::filesystem::create_directories("output");
    std::string filename = "output/blackhole_.mp4";

    std::stringstream ss;
    ss << "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s " << width
       << "x" << height << " -r " << framerate
       << " -i - -c:v libx264 -pix_fmt yuv420p " << filename;

#ifdef _WIN32
    FILE* ffmpeg = _popen(ss.str().c_str(), "wb");
#else
    FILE* ffmpeg = popen(ss.str().c_str(), "w");
#endif
    if (!ffmpeg)
        return 1;

    constexpr double pi = 3.14159265358979323846;
    constexpr double hold_s = 2.0;
    constexpr double orbit_s = 5.0;
    constexpr double peak_elev = 85.0 * pi / 180.0;

    const double length = hold_s + orbit_s;
    const unsigned int frames =
        static_cast<unsigned int>(std::llround(framerate * length));

    const double x0 = cfg.cam_pos.x;
    const double y0 = cfg.cam_pos.y;
    const double z0 = cfg.cam_pos.z;

    const double dir_x0 = cfg.cam_dir.x;
    const double dir_y0 = cfg.cam_dir.y;
    const double dir_z0 = cfg.cam_dir.z;

    const double phi0 = std::atan2(y0, x0);
    const double cos_phi0 = std::cos(phi0);
    const double sin_phi0 = std::sin(phi0);
    const double elev0 = std::atan2(z0, std::hypot(x0, y0));

    auto rotate_vec = [&](double vx, double vy, double vz, double d_elev,
                          double d_phi, double& out_x, double& out_y,
                          double& out_z) {
        const double vr = vx * cos_phi0 + vy * sin_phi0;
        const double vt = -vx * sin_phi0 + vy * cos_phi0;

        const double cos_e = std::cos(d_elev);
        const double sin_e = std::sin(d_elev);
        const double vr_tilted = vr * cos_e - vz * sin_e;
        const double vz_tilted = vr * sin_e + vz * cos_e;

        const double phi = phi0 + d_phi;
        const double cos_p = std::cos(phi);
        const double sin_p = std::sin(phi);
        out_x = vr_tilted * cos_p - vt * sin_p;
        out_y = vr_tilted * sin_p + vt * cos_p;
        out_z = vz_tilted;
    };

    for (std::size_t goon = 0; goon < frames; ++goon) {
        const double t = static_cast<double>(goon) / framerate;

        double u = std::clamp((t - hold_s) / orbit_s, 0.0, 1.0);
        u = u * u * (3.0 - 2.0 * u);

        const double d_phi = 0.0;
        const double target_elev = elev0 + (peak_elev - elev0) * u;
        const double d_elev = target_elev - elev0;

        double x_displacement, y_displacement, z_displacement;
        double x_ang_d, y_ang_d, z_ang_d;

        rotate_vec(x0, y0, z0, d_elev, d_phi, x_displacement, y_displacement,
                   z_displacement);
        rotate_vec(dir_x0, dir_y0, dir_z0, d_elev, d_phi, x_ang_d, y_ang_d,
                   z_ang_d);

        ImageState s = {x_displacement, y_displacement, z_displacement,
                        x_ang_d,        y_ang_d,        z_ang_d,
                        width,          height,         50,
                        0.05,           frames};

        image = create_image(goon, s, skybox_img, cfg);

        double r_raw = std::hypot(s.x_d, s.y_d, s.z_d);   // in units of M
        double dist_rs = r_raw / (2.0 * blackhole::mass); // in units of r_s
        double tf = time_factor(blackhole::mass, r_raw);

        // image = add_label(image, font,
        //                   "distance: " + std::to_string(dist_rs) +
        //                       "r_s\ntime_factor: " + std::to_string(tf),
        //                   s.height / 20, static_cast<float>(s.height)
        //                   / 50.f);

        image = add_watermark(image, font, s.height / 40,
                              static_cast<float>(s.height) / 60.f);
        fwrite(image.getPixelsPtr(), 1, width * height * 4, ffmpeg);
    }

#ifdef _WIN32
    _pclose(ffmpeg);
#else
    pclose(ffmpeg);
#endif

    return 0;
}

int main() {

    config cfg;
    try {
        cfg = parseConfig("kerrball.config");
        std::cout << "Loaded " << cfg.width << "x" << cfg.height
                  << " | Mass: " << cfg.mass << " | Spin: " << cfg.spin << "\n";
    } catch (const std::exception& e) {
        std::cerr << "Config error: " << e.what() << "\n";
        return 1;
    }

    sf::Image skybox_img;
    if (!skybox_img.loadFromFile("starmap_16k.png")) {
        exit(1);
    }

    sf::Font font;
    if (!font.openFromFile("DejaVuSans.ttf")) {
        throw std::runtime_error("Failed to load font");
    }

    blackhole::spin = cfg.spin;

    if (!cfg.image) {
        const unsigned int width_px = cfg.width;
        const unsigned int height_px = cfg.height;
        const unsigned int fps = cfg.fps;
        const unsigned int length_s = cfg.length_s;

        video(cfg, skybox_img, font);
    }

    else {
        const unsigned int width_px = cfg.width;
        const unsigned int height_px = cfg.height;

        ImageState s = {cfg.cam_pos.x, cfg.cam_pos.y,  cfg.cam_pos.z,
                        cfg.cam_dir.x, cfg.cam_dir.y,  cfg.cam_dir.z,
                        width_px,      height_px,      200,
                        0.05,          (unsigned int)1};

        auto start = std::chrono::steady_clock::now();
        auto image = create_image(0, s, skybox_img, cfg);

        double r_raw = std::hypot(s.x_d, s.y_d, s.z_d);   // in units of M
        double dist_rs = r_raw / (2.0 * blackhole::mass); // in units of r_s
        double tf =
            time_factor(blackhole::mass, r_raw); // pass r_raw, not dist_rs

        // image = add_label(image, font,
        //                   "distance: " + std::to_string(dist_rs) +
        //                       "r_s\ntime_factor: " + std::to_string(tf),
        //                   s.height / 20, static_cast<float>(s.height)
        //                   / 50.f);
        image = add_watermark(image, font, s.height / 40,
                              static_cast<float>(s.height) / 60.f);
        auto end = std::chrono::steady_clock::now();

        std::chrono::duration<double> elapsed = end - start;
        std::cout << "Time: " << elapsed.count() << " s\n";

        std::filesystem::create_directories("output");
        (void)image.saveToFile("output/blackhole.png");

        // std::string rclone_cmd =
        //     "rclone copy \"output/blackhole.png\" remote:KerrBall
        //     --progress";
        // int rc = std::system(rclone_cmd.c_str());
        // if (rc != 0) {
        //     std::cerr << "rclone upload failed (exit code " << rc << ")\n";
        //``}

        std::cout << "Max_H = " << blackhole::max_H << std::endl;
        ;
    }

    return 0;
}
