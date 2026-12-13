#include <SFML/Graphics.hpp>
#include <SFML/System/Vector2.hpp>
#include <cmath>
#include <deque>
#include <iomanip>
#include <iostream>

#define geometric_units 1

#if geometric_units

constexpr double G = 1;
constexpr double c = 1;

#else

constexpr double G = 6.6743e-11;
constexpr double c = 299792458;

#endif

constexpr double max_r = 100.0;

constexpr double mass = 1;
constexpr double schwarzschildRadius = 2 * G * mass / (c * c); // 2
constexpr double standardGravity = G * mass;
constexpr float scalingFactor = 20.0; // pixels/m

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
    const double f = 1 - rs / s.r;

    // completely ignore φ and dφ/dλ for now
    deriv.vt = -rs / (s.r * s.r * f) * s.vt * s.vr;
    deriv.vr = -rs * f / (2 * s.r * s.r) * s.vt * s.vt +
               rs / (2 * s.r * s.r * f) * s.vr * s.vr +
               s.r * f * (s.vth * s.vth + std::sin(s.th) * std::sin(s.th) * 0);
    deriv.vth = -2 / s.r * s.vr * s.vth + std::sin(s.th) * std::cos(s.th) * 0;
    deriv.vph = 0;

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

int main() {
    sf::RenderWindow window(sf::VideoMode({800, 600}), "KerBall");
    window.setFramerateLimit(60);

    float render_radius =
        static_cast<float>(schwarzschildRadius) * scalingFactor;

    sf::CircleShape blackhole(render_radius);
    blackhole.setOrigin({render_radius, render_radius});
    blackhole.setFillColor(sf::Color(100, 250, 50));

    float pRadius = 5.0f;
    sf::CircleShape particle(pRadius);
    particle.setOrigin({pRadius, pRadius});
    particle.setFillColor(sf::Color::White);

    const std::size_t maxTrailPoints = 500;
    std::deque<sf::Vector2<double>> trailHistory;
    sf::VertexArray trailVertices(sf::PrimitiveType::LineStrip);

    double pos_t = 0;
    double pos_r = 5;
    double pos_th = 0;

    double f = 1.0 - schwarzschildRadius / pos_r;

    double dist = schwarzschildRadius * 3.0 * std::sqrt(3.0) / 2.0 + 0.001;
    double alpha = std::asin((dist / pos_r) * std::sqrt(f));

    double vel_r = -c * std::sqrt(f) * std::cos(alpha);
    double vel_th = (c * std::sin(alpha)) / pos_r;
    double vel_t = get_init_time_vel(f, vel_r, pos_r, vel_th, pos_th, 0.0);
    sf::Vector2<double> pos = {pos_r * std::cos(pos_th),
                               pos_r * std::sin(pos_th)};

    State s = {pos_t, pos_r, pos_th, 0, vel_t, vel_r, vel_th, 0};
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

        if (trailHistory.empty() ||
            (pos - trailHistory.back()).length() > 0.05) {
            trailHistory.push_back(pos);
            if (trailHistory.size() > maxTrailPoints) {
                trailHistory.pop_front();
            }
        }

        if (s.r > schwarzschildRadius * 1.01 && s.r < max_r) {
            s = step(s, dt);
        }
        pos = {s.r * std::cos(s.th), s.r * std::sin(s.th)};
        auto [r, theta] = std::pair<double, double>{s.r, s.th};

        // null condition check
        double err =
            f * s.vt * s.vt - (s.vr * s.vr) / f - s.r * s.r * s.vth * s.vth;

        std::cout << err << std::endl;

        // std::cout << schwarzschild_metric(mass, r, theta, 0) << std::endl;
        // std::cout << schwarzschild_metric(mass, r, theta, 1) << std::endl;
        // std::cout << schwarzschild_metric(mass, r, theta, 2) << std::endl;
        // std::cout << schwarzschild_metric(mass, r, theta, 3) << std::endl;
        // std::cout << 1 / time_factor(mass, r) << std::endl;
        // std::cout << schwarzschildRadius << " " << r << std::endl;
        // std::cout << std::endl;

        sf::Vector2f center = sf::Vector2f(window.getSize()) / 2.0f;
        blackhole.setPosition(center);
        particle.setPosition(center + sf::Vector2f(pos) * scalingFactor);

        trailVertices.resize(trailHistory.size());
        for (std::size_t i = 0; i < trailHistory.size(); ++i) {
            float ratio = static_cast<float>(i) / trailHistory.size();
            auto alpha = static_cast<std::uint8_t>(ratio * 255.0f);

            trailVertices[i].position =
                center + sf::Vector2f(trailHistory[i]) * scalingFactor;
            trailVertices[i].color = sf::Color(255, 255, 255, alpha);
        }

        blackhole.setPosition(center);
        particle.setPosition(center + sf::Vector2f(pos) * scalingFactor);

        window.clear(sf::Color::Black);

        window.draw(trailVertices);
        window.draw(blackhole);

        window.display();
    }

    return 0;
}
