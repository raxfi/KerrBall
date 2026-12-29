#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>

#include "math.hpp"

enum Background { Black, starmap16k, starmap6k };

struct config {
    double mass;
    double spin;
    bool accretionDisk;
    double accretionDiskInnerRadius;
    double accretionDiskOuterRadius;
    bool redshift;
    bool beaming;
    Background bg;

    bool cam_cartesian;
    bool look_at_center;
    Vec3 cam_pos;
    Vec3 cam_dir;
    Spherical cam_pos_sph;

    bool image; // if false then video
    unsigned int width;
    unsigned int height;
    unsigned int fps;
    double length_s;
    Vec3 cam_vel;
    Vec3 cam_angular_vel;
    Spherical cam_vel_sph;
};

namespace kerrball_detail {

constexpr double kPi = 3.14159265358979323846;

inline const char* kDefaultConfigText = R"(#  Kerrball Simulation Configuration

# Coordinates:
#   (x, y, z)         Cartesian Vec3
#   <r, theta, phi>   Spherical      (supports deg, rad, pi)
# Example <4, 1/2pi, 1/4pi>
#
# Cartesian coordinates and distances (like disk_inner_radius) are given in multiples of the mass of the black hole. 
# For example 2 will be exactly at the event horizon and ~5.4 is at the photon sphere. It's recommended putting the inner radius of the accretion disk far from the photon sphere (e.g. 8 or more)



[blackhole]
mass               = 1.0
disk               = on
disk_inner_radius  = 6
disk_outer_radius  = 22
background         = starmap16k       # Black | starmap16k
redshift           = off

[camera]
pos                = (-100, 0, 5)
dir                = (0, 0, 0)
vel                = (10, 0, 3)
angular_vel        = (0, 0, 0)

[output]
mode               = image           # image | video @ 60fps
resolution         = 192x108       # WxH or preset: 720p, 1080p, 1440p, 4k
length_s           = 5              # video length in seconds (or 10s, 2m)

[experimental]
redshift           = off
)";

inline std::string trim(std::string s) {
    auto notSpace = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), notSpace));
    s.erase(std::find_if(s.rbegin(), s.rend(), notSpace).base(), s.end());
    return s;
}

inline std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

inline std::string stripComments(const std::string& line) {
    auto hashPos = line.find('#');
    auto slashPos = line.find("//");
    auto pos = std::min(hashPos, slashPos);
    return (pos == std::string::npos) ? line : line.substr(0, pos);
}

inline double parseStrictDouble(const std::string& s, int lineNo) {
    std::string t = trim(s);
    if (t.empty()) {
        throw std::runtime_error("Line " + std::to_string(lineNo) +
                                 ": empty number");
    }
    size_t idx = 0;
    double val = std::stod(t, &idx);
    if (idx != t.size()) {
        throw std::runtime_error("Line " + std::to_string(lineNo) +
                                 ": invalid number '" + s + "'");
    }
    return val;
}

// Supports: plain numbers, fractions (1/2), deg (90deg), rad (1.5rad),
// and pi expressions (pi, -pi, 0.5pi, 1/2pi, -1/4pi, pi/2, 3pi/4).
inline double parseNumber(const std::string& raw, int lineNo,
                          bool allowAngles = false) {
    std::string s = toLower(trim(raw));
    try {
        double scale = 1.0;

        if (allowAngles) {
            if (s.size() > 3 && s.substr(s.size() - 3) == "deg") {
                scale = kPi / 180.0;
                s = trim(s.substr(0, s.size() - 3));
            } else if (s.size() > 3 && s.substr(s.size() - 3) == "rad") {
                s = trim(s.substr(0, s.size() - 3));
            } else {
                auto piPos = s.find("pi");
                if (piPos != std::string::npos) {
                    scale = kPi;
                    std::string before = trim(s.substr(0, piPos));
                    std::string after = trim(s.substr(piPos + 2));

                    if (!before.empty() && before.back() == '*') {
                        before = trim(before.substr(0, before.size() - 1));
                    }

                    // Case 1: pi/2 or 3pi/4
                    if (!after.empty()) {
                        if (after.front() != '/') {
                            throw std::runtime_error(
                                "unexpected suffix after pi");
                        }
                        double denom =
                            parseStrictDouble(after.substr(1), lineNo);
                        if (denom == 0.0)
                            throw std::runtime_error("division by zero");
                        double numer = 1.0;
                        if (before == "-")
                            numer = -1.0;
                        else if (!before.empty() && before != "+")
                            numer = parseStrictDouble(before, lineNo);
                        return (numer * kPi) / denom;
                    }

                    // Case 2: pi, -pi, 0.5pi, 1/2pi, -1/4pi
                    if (before.empty() || before == "+")
                        return kPi;
                    if (before == "-")
                        return -kPi;
                    s = before;
                }
            }
        }

        // Handle plain fraction a/b (e.g. 1/2, -1/4)
        auto slashPos = s.find('/');
        if (slashPos != std::string::npos) {
            double numer = parseStrictDouble(s.substr(0, slashPos), lineNo);
            double denom = parseStrictDouble(s.substr(slashPos + 1), lineNo);
            if (denom == 0.0)
                throw std::runtime_error("division by zero");
            return (numer / denom) * scale;
        }

        return parseStrictDouble(s, lineNo) * scale;
    } catch (const std::exception&) {
        throw std::runtime_error("Line " + std::to_string(lineNo) +
                                 ": invalid number '" + raw + "'");
    }
}

inline double parseDurationSeconds(const std::string& raw, int lineNo) {
    std::string s = toLower(trim(raw));
    double scale = 1.0;

    if (s.size() > 3 && s.substr(s.size() - 3) == "sec") {
        s = trim(s.substr(0, s.size() - 3));
    } else if (s.size() > 3 && s.substr(s.size() - 3) == "min") {
        scale = 60.0;
        s = trim(s.substr(0, s.size() - 3));
    } else if (s.size() > 1 && s.back() == 's') {
        s = trim(s.substr(0, s.size() - 1));
    } else if (s.size() > 1 && s.back() == 'm') {
        scale = 60.0;
        s = trim(s.substr(0, s.size() - 1));
    }

    double val = parseNumber(s, lineNo, false) * scale;
    if (val < 0.0) {
        throw std::runtime_error("Line " + std::to_string(lineNo) +
                                 ": duration cannot be negative '" + raw + "'");
    }
    return val;
}

inline bool parseBool(const std::string& raw, int lineNo) {
    std::string v = toLower(trim(raw));
    if (v == "true" || v == "on" || v == "yes" || v == "1")
        return true;
    if (v == "false" || v == "off" || v == "no" || v == "0")
        return false;
    throw std::runtime_error("Line " + std::to_string(lineNo) +
                             ": invalid boolean '" + raw + "'");
}

inline unsigned int parseUInt(const std::string& raw, int lineNo) {
    try {
        std::string t = trim(raw);
        size_t idx = 0;
        long val = std::stol(t, &idx);
        if (idx != t.size() || val < 0)
            throw std::out_of_range("invalid uint");
        return static_cast<unsigned int>(val);
    } catch (...) {
        throw std::runtime_error("Line " + std::to_string(lineNo) +
                                 ": invalid unsigned int '" + raw + "'");
    }
}

inline std::tuple<double, double, double>
parseTriple(const std::string& raw, char openCh, char closeCh, int lineNo,
            bool angleA = false, bool angleB = false, bool angleC = false) {
    std::string s = trim(raw);
    if (s.size() < 5 || s.front() != openCh || s.back() != closeCh) {
        throw std::runtime_error("Line " + std::to_string(lineNo) +
                                 ": expected 3 values wrapped in " + openCh +
                                 "..." + closeCh);
    }
    std::string inner = s.substr(1, s.size() - 2);
    std::stringstream ss(inner);
    std::string a, b, c, extra;
    if (!std::getline(ss, a, ',') || !std::getline(ss, b, ',') ||
        !std::getline(ss, c, ',') || std::getline(ss, extra, ',')) {
        throw std::runtime_error("Line " + std::to_string(lineNo) +
                                 ": expected exactly 3 comma-separated values");
    }
    return {parseNumber(a, lineNo, angleA), parseNumber(b, lineNo, angleB),
            parseNumber(c, lineNo, angleC)};
}

inline Background parseBackground(const std::string& raw, int lineNo) {
    std::string v = toLower(trim(raw));
    if (v == "black" || v == "none")
        return Background::Black;
    if (v == "starmap16k" || v == "16k")
        return Background::starmap16k;
    if (v == "starmap6k" || v == "6k")
        return Background::starmap6k;
    throw std::runtime_error("Line " + std::to_string(lineNo) +
                             ": unknown background '" + raw +
                             "' (use Black, starmap16k, or starmap6k)");
}

inline void parseResolution(const std::string& raw, unsigned int& w,
                            unsigned int& h, int lineNo) {
    std::string v = toLower(trim(raw));
    if (v == "720p") {
        w = 1280;
        h = 720;
        return;
    }
    if (v == "1080p") {
        w = 1920;
        h = 1080;
        return;
    }
    if (v == "1440p") {
        w = 2560;
        h = 1440;
        return;
    }
    if (v == "4k") {
        w = 3840;
        h = 2160;
        return;
    }

    auto xPos = v.find('x');
    if (xPos == std::string::npos) {
        throw std::runtime_error("Line " + std::to_string(lineNo) +
                                 ": invalid resolution '" + raw +
                                 "' (use WxH, e.g. 1920x1080)");
    }
    w = parseUInt(v.substr(0, xPos), lineNo);
    h = parseUInt(v.substr(xPos + 1), lineNo);
}

inline void parseMode(const std::string& raw, bool& isImage, unsigned int& fps,
                      int lineNo) {
    std::string v = toLower(trim(raw));
    if (v == "image") {
        isImage = true;
        return;
    }
    if (v.rfind("video", 0) == 0) {
        isImage = false;
        auto atPos = v.find('@');
        if (atPos != std::string::npos) {
            std::string fpsStr = trim(v.substr(atPos + 1));
            if (fpsStr.size() > 3 &&
                fpsStr.substr(fpsStr.size() - 3) == "fps") {
                fpsStr = fpsStr.substr(0, fpsStr.size() - 3);
            }
            fps = parseUInt(fpsStr, lineNo);
        }
        return;
    }
    throw std::runtime_error("Line " + std::to_string(lineNo) +
                             ": invalid mode '" + raw +
                             "' (use 'image' or 'video @ 60fps')");
}

inline void writeDefaultConfig(const std::string& filename) {
    std::ofstream out(filename);
    if (!out.is_open()) {
        throw std::runtime_error("Could not create default config file: " +
                                 filename);
    }
    out << kDefaultConfigText;
}

} // namespace kerrball_detail

inline config defaultConfig() {
    config c{};
    c.mass = 1.0;
    c.spin = 0.0;
    c.accretionDisk = true;
    c.accretionDiskInnerRadius = 5.0;
    c.accretionDiskOuterRadius = 16.0;
    c.redshift = true;
    c.beaming = true;
    c.bg = Background::starmap6k;

    c.cam_cartesian = true;
    c.look_at_center = false;
    c.cam_pos = Vec3{0.0, 2.0, -15.0};
    c.cam_dir = Vec3{0.0, 0.0, 0.0};
    c.cam_pos_sph = Spherical{15.0, kerrball_detail::kPi / 2.0, 0.0};

    c.image = true;
    c.width = 1920;
    c.height = 1080;
    c.fps = 60;
    c.length_s = 10.0;
    c.cam_vel = Vec3{0.0, 0.0, 0.0};
    c.cam_angular_vel = Vec3{0.0, 0.0, 0.0};
    c.cam_vel_sph = Spherical{0.0, 0.0, 0.0};
    return c;
}

inline config parseConfig(const std::string& filename = "kerrball.config") {
    using namespace kerrball_detail;

    std::ifstream file(filename);
    if (!file.is_open()) {
        writeDefaultConfig(filename);
        file.open(filename);
        if (!file.is_open()) {
            throw std::runtime_error(
                "Created default config, but failed to reopen: " + filename);
        }
    }

    config cfg = defaultConfig();
    std::string section;
    std::string line;
    int lineNo = 0;

    while (std::getline(file, line)) {
        ++lineNo;
        line = trim(stripComments(line));
        if (line.empty())
            continue;

        if (line.front() == '[' && line.back() == ']') {
            section = toLower(trim(line.substr(1, line.size() - 2)));
            continue;
        }

        auto eq = line.find('=');
        if (eq == std::string::npos) {
            throw std::runtime_error("Line " + std::to_string(lineNo) +
                                     ": expected 'key = value'");
        }

        std::string key = toLower(trim(line.substr(0, eq)));
        std::string val = trim(line.substr(eq + 1));
        std::string fullKey = section.empty() ? key : (section + "." + key);

        if (key == "mass") {
            cfg.mass = parseNumber(val, lineNo);
        } else if (key == "spin") {
            cfg.spin = parseNumber(val, lineNo);
        } else if (key == "accretiondisk" || key == "disk") {
            cfg.accretionDisk = parseBool(val, lineNo);
        } else if (key == "accretiondiskinnerradius" ||
                   key == "disk_inner_radius") {
            cfg.accretionDiskInnerRadius = parseNumber(val, lineNo);
        } else if (key == "accretiondiskouterradius" ||
                   key == "disk_outer_radius") {
            cfg.accretionDiskOuterRadius = parseNumber(val, lineNo);
        } else if (key == "redshift") {
            cfg.redshift = parseBool(val, lineNo);
        } else if (key == "beaming") {
            cfg.beaming = parseBool(val, lineNo);
        } else if (key == "bg" || key == "background") {
            cfg.bg = parseBackground(val, lineNo);
        } else if (key == "cam_cartesian" || fullKey == "camera.cartesian") {
            cfg.cam_cartesian = parseBool(val, lineNo);
        } else if (key == "look_at_center" ||
                   fullKey == "camera.look_at_center") {
            cfg.look_at_center = parseBool(val, lineNo);
        } else if (key == "cam_pos" || fullKey == "camera.pos") {
            if (!val.empty() && val.front() == '<') {
                auto [r, th, ph] =
                    parseTriple(val, '<', '>', lineNo, false, true, true);
                cfg.cam_pos_sph = Spherical{r, th, ph};
                cfg.cam_cartesian = false;
            } else {
                auto [x, y, z] = parseTriple(val, '(', ')', lineNo);
                cfg.cam_pos = Vec3{x, y, z};
                cfg.cam_cartesian = true;
            }
        } else if (key == "cam_pos_sph" || fullKey == "camera.pos_sph") {
            auto [r, th, ph] =
                parseTriple(val, '<', '>', lineNo, false, true, true);
            cfg.cam_pos_sph = Spherical{r, th, ph};
        } else if (key == "cam_dir" || fullKey == "camera.dir") {
            auto [yaw, pitch, roll] =
                parseTriple(val, '(', ')', lineNo, true, true, true);
            cfg.cam_dir = Vec3{yaw, pitch, roll};
        } else if (key == "cam_vel" || fullKey == "camera.vel") {
            if (!val.empty() && val.front() == '<') {
                auto [r, th, ph] =
                    parseTriple(val, '<', '>', lineNo, false, true, true);
                cfg.cam_vel_sph = Spherical{r, th, ph};
            } else {
                auto [x, y, z] = parseTriple(val, '(', ')', lineNo);
                cfg.cam_vel = Vec3{x, y, z};
            }
        } else if (key == "cam_vel_sph" || fullKey == "camera.vel_sph") {
            auto [r, th, ph] =
                parseTriple(val, '<', '>', lineNo, false, true, true);
            cfg.cam_vel_sph = Spherical{r, th, ph};
        } else if (key == "cam_angular_vel" ||
                   fullKey == "camera.angular_vel") {
            auto [dyaw, dpitch, droll] =
                parseTriple(val, '(', ')', lineNo, true, true, true);
            cfg.cam_angular_vel = Vec3{dyaw, dpitch, droll};
        } else if (key == "mode") {
            parseMode(val, cfg.image, cfg.fps, lineNo);
        } else if (key == "image") {
            cfg.image = parseBool(val, lineNo);
        } else if (key == "resolution") {
            parseResolution(val, cfg.width, cfg.height, lineNo);
        } else if (key == "width") {
            cfg.width = parseUInt(val, lineNo);
        } else if (key == "height") {
            cfg.height = parseUInt(val, lineNo);
        } else if (key == "fps") {
            cfg.fps = parseUInt(val, lineNo);
        } else if (key == "length_s" || key == "length") {
            cfg.length_s = parseDurationSeconds(val, lineNo);
        } else {
            throw std::runtime_error("Line " + std::to_string(lineNo) +
                                     ": unknown key '" + key + "'");
        }
    }

    return cfg;
}
