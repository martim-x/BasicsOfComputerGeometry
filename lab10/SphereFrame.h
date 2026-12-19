#pragma once

#include "SphereLightingCore.h"

namespace lab10 {

struct SphericalPosition {
    double radius, azimuth, zenith;
};

struct SphereScene {
    double radius;
    SphericalPosition camera, light;
    ColorRGB color;
    LightingModel model;
};

class SphereFrame {
public:
    // false: параметры совпали, можно сразу вывести готовый кадр.
    bool update(int width, int height, const SphereScene& scene);
    const std::vector<std::uint32_t>& pixels() const { return pixels_; }

private:
    struct Point {
        ProjectedPoint projection;
        double depth;
        std::size_t sample;
        std::uint32_t color;
    };

    void project(const SphereScene& scene);
    void illuminate(const SphereScene& scene);
    void rasterize(int width, int height);

    SphereScene previous_{};
    int width_ = 0, height_ = 0;
    std::vector<SphereSample> samples_;
    std::vector<Point> visible_;
    std::vector<std::uint32_t> pixels_;
};

}
