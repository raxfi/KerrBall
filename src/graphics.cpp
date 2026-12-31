#include "graphics.hpp"
#include <algorithm>
#include <stdexcept>

RGBA operator+(const RGBA& fg, const RGBA& bg) {
    float fa = std::clamp(fg.a / 255.0f, 0.0f, 1.0f);
    float ba = std::clamp(bg.a / 255.0f, 0.0f, 1.0f);

    float outA = fa + ba * (1.0f - fa);
    if (outA < 1.0e-6f) {
        return RGBA{0, 0, 0, 0};
    }

    auto blendChannel = [&](std::uint8_t f, std::uint8_t b) -> std::uint8_t {
        float val = (f * fa + b * ba * (1.0f - fa)) / outA;
        return static_cast<std::uint8_t>(
            std::clamp(std::round(val), 0.0f, 255.0f));
    };

    return RGBA{blendChannel(fg.r, bg.r), blendChannel(fg.g, bg.g),
                blendChannel(fg.b, bg.b),
                static_cast<std::uint8_t>(
                    std::clamp(std::round(outA * 255.0f), 0.0f, 255.0f))};
}

HDR operator*(const HDR& h, const float a) {
    return {h.r * a, h.g * a, h.b * a};
}

HDRBuffer::HDRBuffer(unsigned int w, unsigned int h)
    : width(w), height(h), data(static_cast<std::size_t>(w) * h) {}

HDR& HDRBuffer::operator()(unsigned int x, unsigned int y) {
    return data[static_cast<std::size_t>(y) * width + x];
}

const HDR& HDRBuffer::operator()(unsigned int x, unsigned int y) const {
    return data[static_cast<std::size_t>(y) * width + x];
}

HDR& HDRBuffer::at(unsigned int x, unsigned int y) {
    if (x >= width || y >= height) {
        throw std::out_of_range("HDRBuffer coordinates out of bounds");
    }
    return data[static_cast<std::size_t>(y) * width + x];
}

const HDR& HDRBuffer::at(unsigned int x, unsigned int y) const {
    if (x >= width || y >= height) {
        throw std::out_of_range("HDRBuffer coordinates out of bounds");
    }
    return data[static_cast<std::size_t>(y) * width + x];
}

float sampleBilinear(const HDRBuffer& buf, const float u, const float v) {
    const float fx = u * buf.width - 0.5f;
    const float fy = v * buf.height - 0.5f;

    const float x0 = floor(fx);
    const float y0 = floor(fy);

    const float x1 = x0 + 1;
    const float y1 = y0 + 1;

    const float tx = fx - x0;
    const float ty = fy - y0;

    return 0.0;
}
