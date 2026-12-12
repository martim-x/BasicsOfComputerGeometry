#include "SurfaceCore.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <istream>
#include <limits>

namespace lab8 {
    namespace {

        constexpr double pi = 3.14159265358979323846;
        constexpr double sphere_radius = 3.0;
        constexpr double domain_epsilon = 1e-12;

        bool finite(double value)
        {
            return std::isfinite(value);
        }

        Vec3 add(const Vec3& a, const Vec3& b)
        {
            return { a.x + b.x, a.y + b.y, a.z + b.z };
        }

        Vec3 scale(const Vec3& point, double factor)
        {
            return { point.x * factor, point.y * factor, point.z * factor };
        }

        double dot(const Vec3& a, const Vec3& b)
        {
            return a.x * b.x + a.y * b.y + a.z * b.z;
        }

        Vec3 centroid(const Triangle& triangle)
        {
            return scale(add(add(triangle.p0, triangle.p1), triangle.p2), 1.0 / 3.0);
        }

        bool grid_count(double minimum, double maximum, double step, std::size_t& count)
        {
            if (!finite(minimum) || !finite(maximum) || !finite(step) || step <= 0.0 || maximum < minimum) {
                return false;
            }
            const double intervals = (maximum - minimum) / step;
            if (!finite(intervals) || intervals > 100000.0) {
                return false;
            }
            const double rounded = std::round(intervals);
            if (std::abs(intervals - rounded) > domain_epsilon * std::max(1.0, intervals)) {
                return false;
            }
            count = static_cast<std::size_t>(rounded);
            return count > 0;
        }

    }

    bool ReadCameraAngles(std::istream& input, Camera& camera)
    {
        Camera next;
        if (!(input >> next.azimuth >> next.zenith) || !finite(next.azimuth) ||
            !finite(next.zenith) || next.zenith < 0.0 || next.zenith > 180.0 ||
            !((input >> std::ws).eof())) {
            return false;
        }
        next.azimuth = std::fmod(next.azimuth, 360.0);
        if (next.azimuth < 0.0) next.azimuth += 360.0;
        if (next.azimuth >= 360.0 || next.azimuth == 0.0) next.azimuth = 0.0;
        camera = next;
        return true;
    }

    bool EvaluateSurface(SurfaceKind kind, double x, double y, double& z)
    {
        if (!finite(x) || !finite(y)) {
            return false;
        }
        switch (kind) {
        case SurfaceKind::EllipticParaboloid:
            z = x * x + y * y;
            return finite(z);
        case SurfaceKind::HyperbolicParaboloid:
            z = x * x - y * y;
            return finite(z);
        case SurfaceKind::UpperHemisphere: {
            const double radicand = sphere_radius * sphere_radius - x * x - y * y;
            if (radicand < -domain_epsilon) {
                return false;
            }
            z = std::sqrt(std::max(0.0, radicand));
            return finite(z);
        }
        }
        return false;
    }

    std::vector<Triangle> BuildSurface(SurfaceKind kind, double x_min, double x_max,
        double y_min, double y_max, double step)
    {
        std::size_t x_intervals = 0;
        std::size_t y_intervals = 0;
        if (!grid_count(x_min, x_max, step, x_intervals) ||
            !grid_count(y_min, y_max, step, y_intervals)) {
            return {};
        }

        struct Sample {
            Vec3 point{};
            bool valid = false;
        };

        // 1а. Заполняем узлы сетки: x = x_min + i*step, y = y_min + j*step.
        // Например, для параболоида [-5; 5] при шаге 0.25 получаем 40 интервалов
        // и 41 узел по каждой оси: оба конца диапазона входят в сетку.
        // EvaluateSurface считает высоту z и сообщает, существует ли точка.
        // Пока ничего не рисуем: grid хранит только точки (x, y, z) и признак valid.
        std::vector<std::vector<Sample>> grid(x_intervals + 1,
            std::vector<Sample>(y_intervals + 1));
        for (std::size_t i = 0; i <= x_intervals; ++i) {
            const double x = x_min + static_cast<double>(i) * step;
            for (std::size_t j = 0; j <= y_intervals; ++j) {
                const double y = y_min + static_cast<double>(j) * step;
                double z = 0.0;
                const bool valid = EvaluateSurface(kind, x, y, z);
                grid[i][j] = { { x, y, z }, valid };
            }
        }

        // 1б. Берём четыре соседних узла одной ячейки по обходу: p00, p10, p11, p01.
        // Первые две цифры в имени показывают смещение индексов (i, j) на 0 или 1.
        // Для параболоида z = x*x + y*y ячейка от (0, 0) до (0.25, 0.25)
        // даёт высоты углов 0, 0.0625, 0.125 и 0.0625 в этом порядке.
        // Диагональ p00–p11 даёт треугольники (p00, p10, p11) и (p00, p11, p01).
        // Каждый push_back сохраняет три готовые 3D-вершины и depth = 0 до сортировки.
        // Для каждого параболоида получается 40*40 ячеек по 2 треугольника, всего 3200.
        std::vector<Triangle> triangles;
        for (std::size_t i = 0; i < x_intervals; ++i) {
            for (std::size_t j = 0; j < y_intervals; ++j) {
                const Sample& p00 = grid[i][j];
                const Sample& p10 = grid[i + 1][j];
                const Sample& p11 = grid[i + 1][j + 1];
                const Sample& p01 = grid[i][j + 1];
                if (p00.valid && p10.valid && p11.valid && p01.valid) {
                    triangles.push_back({ p00.point, p10.point, p11.point, 0.0 });
                    triangles.push_back({ p00.point, p11.point, p01.point, 0.0 });
                }
                else if (kind == SurfaceKind::UpperHemisphere) {
                    // У полусферы допустимы только точки над кругом x*x + y*y <= 9.
                    // На краю обходим рёбра ячейки: оставляем допустимые углы и там,
                    // где ребро пересекает окружность, добавляем точку экватора (z = 0).
                    const std::array<const Sample*, 4> corners{ &p00, &p10, &p11, &p01 };
                    std::array<Vec3, 8> polygon{};
                    std::size_t count = 0;
                    for (std::size_t k = 0; k < corners.size(); ++k) {
                        const Sample& a = *corners[k];
                        const Sample& b = *corners[(k + 1) % corners.size()];
                        if (a.valid) {
                            polygon[count++] = a.point;
                        }
                        if (a.valid != b.valid) {
                            const Vec3& inside = a.valid ? a.point : b.point;
                            if (inside.z == 0.0) {
                                continue;
                            }
                            const Vec3& outside = a.valid ? b.point : a.point;
                            if (inside.x == outside.x) {
                                const double y = std::sqrt(std::max(0.0, sphere_radius * sphere_radius - inside.x * inside.x));
                                polygon[count++] = { inside.x, std::copysign(y, outside.y), 0.0 };
                            }
                            else {
                                const double x = std::sqrt(std::max(0.0, sphere_radius * sphere_radius - inside.y * inside.y));
                                polygon[count++] = { std::copysign(x, outside.x), inside.y, 0.0 };
                            }
                        }
                    }
                    // Разбиваем получившийся многоугольник на треугольники от первой вершины.
                    for (std::size_t k = 1; k + 1 < count; ++k) {
                        triangles.push_back({ polygon[0], polygon[k], polygon[k + 1], 0.0 });
                    }
                }
            }
        }
        return triangles;
    }

    Vec3 CameraDirection(double azimuth_degrees, double zenith_degrees)
    {
        const double azimuth = azimuth_degrees * pi / 180.0;
        const double zenith = zenith_degrees * pi / 180.0;
        return { std::sin(zenith) * std::cos(azimuth),
                std::sin(zenith) * std::sin(azimuth),
                std::cos(zenith) };
    }

    ProjectedPoint ProjectPoint(const Vec3& point, double azimuth_degrees,
        double zenith_degrees)
    {
        const double azimuth = azimuth_degrees * pi / 180.0;
        const double zenith = zenith_degrees * pi / 180.0;
        const Vec3 right{ -std::sin(azimuth), std::cos(azimuth), 0.0 };
        const Vec3 up{ -std::cos(zenith) * std::cos(azimuth),
                      -std::cos(zenith) * std::sin(azimuth),
                      std::sin(zenith) };
        // Координаты на плоскости камеры: сколько от точки приходится на «вправо»
        // и сколько на «вверх». Ни размер окна, ни пиксели здесь ещё не участвуют.
        return { dot(point, right), dot(point, up) };
    }

    void SortFarToNear(std::vector<Triangle>& triangles, const Vec3& camera_direction)
    {
        const double length = std::sqrt(dot(camera_direction, camera_direction));
        if (!finite(length) || length <= std::numeric_limits<double>::epsilon()) {
            return;
        }
        // 2а. Делаем направление к камере единичным, чтобы измерять глубину вдоль него.
        const Vec3 direction = scale(camera_direction, 1.0 / length);
        // 2б. Центр — среднее трёх вершин. Скалярное произведение центра с direction
        // даёт его координату вдоль направления к камере, а не расстояние до неё.
        // Сверху это высота z, со стороны +X это x; при повороте камеры глубины меняются.
        // Например, для центра (1/6, 1/12, 1/16) и направления примерно (0.5, 0.5, 0.7071)
        // получаем depth ≈ (1/6)*0.5 + (1/12)*0.5 + (1/16)*0.7071 ≈ 0.1692.
        for (Triangle& triangle : triangles) {
            triangle.depth = dot(centroid(triangle), direction);
        }
        // 2в. Чем больше depth, тем ближе центр по глубине: 2, 0, 1 превращается в 0, 1, 2.
        // stable_sort сохраняет порядок при равных глубинах. Вершины не меняем,
        // меняем только порядок треугольников, который затем использует CPlot3D::Draw.
        // Глубина центра — приближение: при сложных перекрытиях она не всегда даёт верный порядок.
        std::stable_sort(triangles.begin(), triangles.end(),
            [](const Triangle& a, const Triangle& b) {
                return a.depth < b.depth;
            });
    }

}
