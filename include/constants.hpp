#pragma once

#include <SFML/Graphics.hpp>

#define geometric_units 1

// why does clangd automatically put a comment at the end, lol??
namespace globals {
inline constexpr int WINDOW_WIDTH = 1280;
inline constexpr int WINDOW_HEIGHT = 720;
inline unsigned int max_r = 200;

#if geometric_units

inline constexpr double G = 1;
inline constexpr double c = 1;

#else

inline constexpr double G = 6.6743e-11;
inline constexpr double c = 299792458;

#endif
} // namespace globals

namespace blackhole {
inline double spin = 0.9;
inline double mass = 1; // unit mass
inline double schwarzschildRadius = 2 * globals::G / (globals::c * globals::c);
inline double max_H = 0;
} // namespace blackhole
