#include "SphereFrame.h"

#include <algorithm>
#include <cmath>

namespace lab10 {
namespace {

// Меньший шаг даёт более плотную сетку. Он должен делить 180° без остатка.
constexpr double step_degrees = 0.5;
constexpr double radians = 3.14159265358979323846 / 180.0;

Vec3 position(const SphericalPosition& p)
{
    return SphericalToCartesian(p.radius, p.azimuth, p.zenith);
}

bool same_light(const SphereScene& a, const SphereScene& b)
{
    return a.light.radius == b.light.radius && a.light.azimuth == b.light.azimuth &&
           a.light.zenith == b.light.zenith && a.color.r == b.color.r &&
           a.color.g == b.color.g && a.color.b == b.color.b && a.model == b.model;
}

}

bool SphereFrame::update(int width, int height, const SphereScene& scene)
{
    if (width <= 0 || height <= 0 || !(scene.radius > 0.0)) return false;

    const bool geometry_changed = scene.radius != previous_.radius;
    const bool view_changed = geometry_changed || scene.camera.azimuth != previous_.camera.azimuth ||
                              scene.camera.zenith != previous_.camera.zenith;
    const bool shading_changed = view_changed || scene.camera.radius != previous_.camera.radius ||
                                 !same_light(scene, previous_);
    if (!shading_changed && width == width_ && height == height_) return false;

    // При изменении размера окна координаты и яркость точек остаются прежними.
    if (geometry_changed) samples_ = SampleSphere(scene.radius, step_degrees, step_degrees);
    if (view_changed) project(scene);
    if (shading_changed) illuminate(scene);
    rasterize(width, height);
    width_ = width;
    height_ = height;
    previous_ = scene;
    return true;
}

void SphereFrame::project(const SphereScene& scene)
{
    const auto& camera = scene.camera;
    const Vec3 direction = SphericalToCartesian(1.0, camera.azimuth, camera.zenith);
    const auto axes = MakeProjection(camera.azimuth, camera.zenith);
    visible_.clear();
    visible_.reserve(samples_.size() / 2 + 1);
    for (std::size_t i = 0; i < samples_.size(); ++i) {
        const auto& sample = samples_[i];
        if (!IsVisible(sample, direction)) continue;
        const auto& n = sample.normal;
        const double depth = n.x * direction.x + n.y * direction.y + n.z * direction.z;
        visible_.push_back({axes.project(n), depth, i, 0});
    }
    // Сортируем только после поворота камеры, а не при каждой перерисовке.
    std::stable_sort(visible_.begin(), visible_.end(), [](const Point& a, const Point& b) {
        return a.depth < b.depth;
    });
}

void SphereFrame::illuminate(const SphereScene& scene)
{
    const Vec3 eye = position(scene.camera);
    const Vec3 lamp = position(scene.light);
    for (auto& point : visible_) {
        const ColorRGB c = Shade(samples_[point.sample], eye, lamp, scene.color, scene.model,
                                 0.8, 0.8, 24.0);
        // В 32-битной DIB байты цвета идут от синего к красному.
        point.color = (std::uint32_t{c.r} << 16) | (std::uint32_t{c.g} << 8) | c.b;
    }
}

void SphereFrame::rasterize(int width, int height)
{
    pixels_.assign(static_cast<std::size_t>(width) * height, 0xffffffu);
    const double radius = std::min(width, height) * 0.5 - 24.0;
    if (radius <= 0.0) return;
    const double cx = width * 0.5, cy = height * 0.5;

    // Для каждой строки заранее находим границы силуэта [left, right).
    struct Span { int left, right; };
    std::vector<Span> rows(height);
    for (int y = 0; y < height; ++y) {
        const double dy = y - cy;
        if (std::abs(dy) > radius) continue;
        const double half = std::sqrt(radius * radius - dy * dy);
        rows[y] = {static_cast<int>(std::ceil(cx - half)), static_cast<int>(cx + half) + 1};
    }

    // Одинаковый круг для каждой точки: ширины его строк достаточно вычислить один раз.
    const int size = static_cast<int>(std::ceil((radius * step_degrees * radians + 1) / std::sqrt(2.0)));
    std::vector<int> half_width(size + 1);
    for (int dy = 0; dy <= size; ++dy) {
        half_width[dy] = static_cast<int>(std::sqrt(double(size) * size - double(dy) * dy));
    }
    for (const auto& point : visible_) {
        const int x = static_cast<int>(std::lround(cx + point.projection.x * radius));
        const int y = static_cast<int>(std::lround(cy - point.projection.y * radius));
        const int bottom = std::min(height - 1, y + size);
        for (int row = std::max(0, y - size); row <= bottom; ++row) {
            const int half = half_width[std::abs(row - y)];
            const int left = std::max(rows[row].left, x - half);
            const int right = std::min(rows[row].right, x + half + 1);
            if (left >= right) continue;
            auto* start = pixels_.data() + static_cast<std::size_t>(row) * width;
            std::fill(start + left, start + right, point.color);
        }
    }
}

}
