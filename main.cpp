#include <SFML/Graphics.hpp>
#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Vector2.hpp>
#include <algorithm>
#include <cmath>
#include <deque>
#include <iomanip>
#include <iostream>
#include <sstream>

#define geometric_units 1

#if geometric_units

constexpr double G = 1;
constexpr double c = 1;

#else

constexpr double G = 6.6743e-11;
constexpr double c = 299792458;

#endif

constexpr double max_r = 100.0;

double mass = 1;
double schwarzschildRadius = 2 * G * mass / (c * c); // 2
double standardGravity = G * mass;
constexpr float scalingFactor = 30.0; // pixels/rs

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

double schwarzschild_radius(double mass) { return 2 * G * mass / (c * c); }

double time_factor(double mass, double r) {
    return std::sqrt(1 - (schwarzschild_radius(mass) / r));
}

double get_init_time_vel(double f, double vr, double r, double vt, double t,
                         double vp) {
    if (f <= 0.0)
        return 0.0;
    return std::sqrt(1 / f *
                     (vr * vr / f + r * r * vt * vt +
                      r * r * std::sin(t) * std::sin(t) * vp * vp));
}

std::pair<double, double> cart2polar(sf::Vector2<double> pos) {
    return {pos.length(), std::atan2(pos.y, pos.x)};
}

struct State {
    double t, r, th, ph, vt, vr, vth, vph;
};

State operator+(const State& a, const State& b) {
    return {a.t + b.t,   a.r + b.r,   a.th + b.th,   a.ph + b.ph,
            a.vt + b.vt, a.vr + b.vr, a.vth + b.vth, a.vph + b.vph};
}
State operator*(const State& s, double h) {
    return {s.t * h,  s.r * h,  s.th * h,  s.ph * h,
            s.vt * h, s.vr * h, s.vth * h, s.vph * h};
}

struct Particle {
    State s;
    std::deque<sf::Vector2<double>> trail;
    sf::Color color;
};

// Makes use of my terminal emulator's ability to print "[symbol] dot" with the
// dot above the symbol and similar. May not work for everyone though
void printState(const State& s) {
    std::cout << std::fixed << std::setprecision(4)
              << "Pos:  t = " << std::setw(9) << s.t
              << " | r = " << std::setw(9) << s.r << " | θ = " << std::setw(9)
              << s.th << " | φ = " << std::setw(9) << s.ph << "\n"
              << "Vel:  t\u0307 = " << std::setw(9) << s.vt
              << " | r\u0307 = " << std::setw(9) << s.vr
              << " | θ\u0307 = " << std::setw(9) << s.vth
              << " | φ\u0307 = " << std::setw(9) << s.vph << "\n\n";
}

// Solutions to the geodesic equation in the schwarzschild metric
State getDerivative(const State& s) {
    State deriv;

    deriv.t = s.vt;
    deriv.r = s.vr;
    deriv.th = s.vth;
    deriv.ph = s.vph;

    const double rs = schwarzschildRadius;
    if (s.r <= rs * 1.001) {
        return {0, 0, 0, 0, 0, 0, 0, 0};
    }

    const double f = 1 - rs / s.r;

    double sin_th = std::sin(s.th);
    if (std::abs(sin_th) < 1e-6) {
        sin_th = (sin_th >= 0.0) ? 1e-6 : -1e-6;
    }

    double cos_th = std::cos(s.th);

    deriv.vt = -rs / (s.r * s.r * f) * s.vt * s.vr;
    deriv.vr = -rs * f / (2.0 * s.r * s.r) * s.vt * s.vt +
               rs / (2.0 * s.r * s.r * f) * s.vr * s.vr +
               s.r * f * (s.vth * s.vth + sin_th * sin_th * s.vph * s.vph);

    deriv.vth = -2.0 / s.r * s.vr * s.vth + sin_th * cos_th * s.vph * s.vph;

    deriv.vph =
        -2.0 / s.r * s.vr * s.vph - 2.0 * (cos_th / sin_th) * s.vth * s.vph;
    2.0 * (cos_th / sin_th) * s.vth* s.vph;

    return deriv;
}

State step(const State& s, double dt) {
    State k1 = getDerivative(s);
    State k2 = getDerivative(s + k1 * (dt * 0.5));
    State k3 = getDerivative(s + k2 * (dt * 0.5));
    State k4 = getDerivative(s + k3 * dt);

    return s + (k1 + k2 * 2.0 + k3 * 2.0 + k4) * (dt / 6.0);
}

void calculate_ray() {
    const double schwarzschildRadius = 1.0; // m
    const double mass = 6.7329e+26;         // kg
    const double standardGravity = G * mass;
    float scalingFactor = 20.0; // pixels/m

    double pos_t = 0;
    double pos_r = 10;
    double pos_th = 0;

    double f = 1 - schwarzschildRadius / pos_r;

    double dist = (3.0 * std::sqrt(3.0) / 2) - 0.005963524;
    double alpha = std::asin(dist / pos_r);
    double vel_r = -c * std::cos(alpha);
    double vel_th = (c * std::sin(alpha)) / pos_r;
    double vel_t = get_init_time_vel(f, vel_r, pos_r, vel_th, pos_th, 0.0);
    sf::Vector2<double> pos = {pos_r * std::cos(pos_th),
                               pos_r * std::sin(pos_th)};

    State s = {pos_t, pos_r, pos_th, 0, vel_t, vel_r, vel_th, 0};
    while (1) {
        s = step(s, 1e-9);
        printState(s);
    }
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

std::vector<Particle> particle_plane(double distance, double size_y,
                                     double size_z, int amount_y, int amount_z,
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
            particles.push_back({s, {}, sf::Color::White});
        }
    }

    return particles;
}

int main_vis() {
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

struct ImageState {
    double y_d;
    double z_d;
    unsigned int width;
    unsigned int height;
    double size;
    double dt;
};

inline const sf::Image create_image(std::size_t goon, ImageState& state) {
    double y_displacement = state.y_d;
    double z_displacement = state.z_d;

    sf::Image image({state.width, state.height}, sf::Color::Black);

    std::vector<Particle> particles =
        particle_plane(-25, state.size, state.size, state.width, state.height,
                       y_displacement, z_displacement);

    double dt = state.dt;

#pragma omp parallel for schedule(dynamic)
    for (std::size_t i = 0; i < particles.size(); i++) {
        Particle& p = particles[i];
        State& s = p.s;

        for (int lol = 0; lol < 10000; lol++) {
            if (s.r <= schwarzschildRadius * 1.05) {
                p.color = sf::Color::Black;
                break;
            }
            if (s.r >= max_r) {
                double hit_y = s.r * std::sin(s.th) * std::sin(s.ph);
                double hit_z = s.r * std::cos(s.th);

                double grid_y = hit_y - y_displacement;
                double grid_z = hit_z - z_displacement;

                double tile_size = 10.0;
                int pat = (static_cast<int>(std::floor(grid_y / tile_size)) +
                           static_cast<int>(std::floor(grid_z / tile_size))) &
                          1;

                p.color = pat ? sf::Color::White : sf::Color(100, 100, 100);
                break;
            }
            double sin_th = std::abs(std::sin(s.th));
            double dt =
                std::clamp(state.dt * (s.r - schwarzschildRadius), 0.01, 0.5);
            if (sin_th < 0.2) {
                dt = std::min(dt, std::max(state.dt * sin_th, 0.002));
            }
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
        }

        if (i % 1000 == 0) {
            std::cout << goon << ": "
                      << static_cast<double>(i) / particles.size() * 100.0
                      << "%" << std::endl;
        }
    }

    for (std::size_t i = 0; i < particles.size(); i++) {
        Particle& p = particles[i];
        image.setPixel(
            {(unsigned int)i % state.width, (unsigned int)i / state.width},
            p.color);
    }

    return image;
}

int video() {
    const unsigned int width = 100;
    const unsigned int height = 100;

    sf::Image image({width, height}, sf::Color::Black);

    float framerate = 12;

    std::stringstream ss;
    ss << "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba -s " << width
       << "x" << height << " -r " << framerate
       << " -i - -c:v libx264 -pix_fmt yuv420p output.mp4";

    FILE* ffmpeg = popen(ss.str().c_str(), "w");
    if (!ffmpeg)
        return 1;

    float length = 2; // s
    double vel_z = 5;
    double vel_y = 5;

    double dt_vid = 1 / framerate;
    for (std::size_t goon = 0; goon < framerate * length; goon++) {
        double y_displacement =
            vel_y * goon * dt_vid - vel_y * framerate * length / 2 * dt_vid;
        double z_displacement =
            vel_z * goon * dt_vid - vel_y * framerate * length / 2 * dt_vid;

        ImageState s = {y_displacement, z_displacement, width, height, 100};

        image = create_image(goon, s);

        std::stringstream name;
        name << "blackhole" << goon << ".png";

        //(void)image.saveToFile(name.str());
        fwrite(image.getPixelsPtr(), 1, width * height * 4, ffmpeg);
    }

    pclose(ffmpeg);

    return 0;
}

int main() {
    const unsigned int width = 500;
    const unsigned int height = 500;

    ImageState s = {4.95, 0, width, height, 50, 0.01};
    auto image = create_image(0, s);

    return 0;
}
