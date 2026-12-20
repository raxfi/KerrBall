#include <SFML/Graphics.hpp>
#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Vector2.hpp>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>

#include "constants.hpp"
#include "differential.hpp"
#include "renderer.hpp"

using blackhole::schwarzschildRadius;
using globals::c;
using globals::G;
using globals::max_r;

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

std::vector<Particle> particle_distance(double distance) {
    double pos_t = 0;
    double pos_r = 10;
    double pos_th = 0;

    double f = 1.0 - schwarzschildRadius / pos_r;

    double dist = schwarzschildRadius * 3.0 * std::sqrt(3.0) / 2.0 + 0.001;
    double alpha = std::asin((dist / pos_r) * std::sqrt(f));

    double vel_r = -c * std::sqrt(f) * std::cos(alpha);
    double vel_th = (c * std::sin(alpha)) / pos_r;
    double vel_t = get_init_time_vel(f, vel_r, pos_r, vel_th, pos_th, 0.0);

    State part1 = {pos_t, pos_r, pos_th, 0, vel_t, vel_r, vel_th, 0};

    std::vector<Particle> particles = {{part1, {}}};
    return particles;
}

void printPositions(const std::vector<Particle>& particles) {
    std::cout << std::fixed << std::setprecision(4);
    for (std::size_t i = 0; i < particles.size(); ++i) {
        const State& s = particles[i].s;
        double x = s.r * std::cos(s.th);
        double y = s.r * std::sin(s.th);

        std::cout << "Particle " << std::setw(2) << i
                  << " | r = " << std::setw(8) << s.r
                  << " | θ = " << std::setw(8) << s.th << " | (x, y) = ("
                  << std::setw(8) << x << ", " << std::setw(8) << y << ")\n";
    }
    std::cout << "\n";
}

std::vector<Particle> particle_wall(double distance, double size, int amount) {
    std::vector<Particle> particles;
    if (amount <= 0)
        return particles;

    for (int i = 0; i < amount; ++i) {
        double y =
            (amount == 1) ? 0.0 : -size / 2.0 + (size * i) / (amount - 1);

        double pos_t = 0.0;
        double pos_r = std::sqrt(distance * distance + y * y);
        double pos_th = std::atan2(y, distance);

        double f = 1.0 - schwarzschildRadius / pos_r;

        double vel_r = c * std::sqrt(f) * std::cos(pos_th);
        double vel_th = -(c * std::sin(pos_th)) / pos_r;
        double vel_t = get_init_time_vel(f, vel_r, pos_r, vel_th, pos_th, 0.0);

        State s = {pos_t, pos_r, pos_th, 0.0, vel_t, vel_r, vel_th, 0.0};
        particles.push_back({s, {}});
    }

    return particles;
}

int main_vis() {
    float scalingFactor = 30.0; // pixels/rs
    sf::RenderWindow window(sf::VideoMode({800, 600}), "KerBall");
    window.setFramerateLimit(60);

    float render_radius =
        static_cast<float>(schwarzschildRadius) * scalingFactor;

    sf::CircleShape blackhole(render_radius);
    blackhole.setOrigin({render_radius, render_radius});
    blackhole.setFillColor(sf::Color(100, 250, 50));

    const std::size_t maxTrailPoints = 500;
    std::deque<sf::Vector2<double>> trailHistory;
    sf::VertexArray trailVertices(sf::PrimitiveType::LineStrip);

    double pos_t = 0;
    double pos_r = 10;
    double pos_th = 0;

    double f = 1.0 - schwarzschildRadius / pos_r;

    double dist = schwarzschildRadius * 3.0 * std::sqrt(3.0) / 2.0 + 0.001;
    double alpha = std::asin((dist / pos_r) * std::sqrt(f));

    double vel_r = -c * std::sqrt(f) * std::cos(alpha);
    double vel_th = (c * std::sin(alpha)) / pos_r;
    double vel_t = get_init_time_vel(f, vel_r, pos_r, vel_th, pos_th, 0.0);

    State part1 = {pos_t, pos_r, pos_th, 0, vel_t, vel_r, vel_th, 0};

    std::vector<Particle> particles = particle_wall(-10, 15, 1000);

    float dt = 0.1;
    while (window.isOpen()) {
        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>())
                window.close();
            if (const auto* resized = event->getIf<sf::Event::Resized>()) {
                sf::FloatRect visibleArea({0.f, 0.f},
                                          sf::Vector2f(resized->size));
                window.setView(sf::View(visibleArea));
            }
        }

        for (auto& p : particles) {
            State& s = p.s;
            if (s.r > schwarzschildRadius * 1.05 && s.r < max_r) {
                s = step(s, dt);
                sf::Vector2<double> pos = {s.r * std::cos(s.th),
                                           s.r * std::sin(s.th)};

                if (p.trail.empty() || (pos - p.trail.back()).length() > 0.05) {
                    p.trail.push_back(pos);
                    if (p.trail.size() > maxTrailPoints) {
                        p.trail.pop_front();
                    }
                }
            }
        }
        printPositions(particles);

        sf::Vector2f center = sf::Vector2f(window.getSize()) / 2.0f;
        blackhole.setPosition(center);

        window.clear(sf::Color::Black);

        for (const auto& p : particles) {
            trailVertices.resize(p.trail.size());
            for (std::size_t i = 0; i < p.trail.size(); ++i) {
                float ratio = static_cast<float>(i) / p.trail.size();
                auto alpha = static_cast<std::uint8_t>(ratio * 255.0f);

                trailVertices[i].position =
                    center + sf::Vector2f(p.trail[i]) * scalingFactor;
                trailVertices[i].color = sf::Color(255, 255, 255, alpha);
            }
            window.draw(trailVertices);
        }

        blackhole.setPosition(center);

        window.draw(blackhole);

        window.display();
    }

    return 0;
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

int video(unsigned int w, unsigned int h, float frame, float len) {
    const unsigned int width = w;
    const unsigned int height = h;

    sf::Image image({width, height}, sf::Color::Black);

    float framerate = frame;

    std::filesystem::create_directories("media");
    std::string filename = "media/blackhole_" + random_string(8) + ".mp4";

    std::stringstream ss;
    ss << "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s " << width
       << "x" << height << " -r " << framerate
       << " -i - -c:v libx264 -pix_fmt yuv420p " << filename;

    FILE* ffmpeg = popen(ss.str().c_str(), "w");
    if (!ffmpeg)
        return 1;

    float length = len; // s
    double vel_z = 0.1;
    double vel_y = 0.1;

    unsigned int frames = framerate * length;

    double dt_vid = 1 / framerate;
    for (std::size_t goon = 0; goon < framerate * length; goon++) {
        double y_displacement =
            vel_y * goon * dt_vid - vel_y * framerate * length / 2 * dt_vid;
        double z_displacement =
            vel_z * goon * dt_vid - vel_y * framerate * length / 2 * dt_vid;

        ImageState s = {y_displacement, z_displacement, width, height, 50,
                        0.05,           frames};

        image = create_image(goon, s);

        std::stringstream name;
        name << "blackhole" << goon << ".png";

        fwrite(image.getPixelsPtr(), 1, width * height * 4, ffmpeg);
    }

    pclose(ffmpeg);

    std::string rclone_cmd = "rclone copy " + filename + " remote: --progress";
    std::system(rclone_cmd.c_str());

    return 0;
}

#define VIDEO 0

int main() {

#if VIDEO
    const unsigned int width_px = 192;
    const unsigned int height_px = 108;
    const unsigned int fps = 30;
    const unsigned int length_s = 3;

    video(width_px, height_px, fps, length_s);

#else

    const unsigned int width_px = 1920;
    const unsigned int height_px = 1080;

    ImageState s = {0, 0, width_px, height_px, 200, 0.05};

    auto start = std::chrono::steady_clock::now();
    auto image = create_image(0, s);
    auto end = std::chrono::steady_clock::now();

    std::chrono::duration<double> elapsed = end - start;
    std::cout << "Time: " << elapsed.count() << " s\n";

    std::filesystem::create_directories("media");
    (void)image.saveToFile("media/blackhole.png");
#endif

    return 0;
}
