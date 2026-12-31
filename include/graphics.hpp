#pragma once

#include <cinttypes>
#include <cmath>
#include <vector>

struct RGB {
    uint8_t r, g, b;
};

struct HDR {
    float r, g, b;
};
HDR operator*(const HDR& h, const float a);

struct HDRBuffer {
    unsigned int width = 0;
    unsigned int height = 0;
    std::vector<HDR> data;

    HDRBuffer() = default;
    HDRBuffer(unsigned int w, unsigned int h);

    HDR& operator()(unsigned int x, unsigned int y);
    const HDR& operator()(unsigned int x, unsigned int y) const;

    HDR& at(unsigned int x, unsigned int y);
    const HDR& at(unsigned int x, unsigned int y) const;
};
;

struct RGBA {
    std::uint8_t r;
    std::uint8_t g;
    std::uint8_t b;
    std::uint8_t a;
};

RGBA operator+(const RGBA& fg, const RGBA& bg);
