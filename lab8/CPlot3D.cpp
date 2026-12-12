#include "CPlot3D.h"

#include <cmath>
#include <vector>

namespace lab8 {
    namespace {

        struct ScreenTriangle {
            ProjectedPoint points[3];
        };

        void include_point(const ProjectedPoint& point, double& min_x, double& max_x,
            double& min_y, double& max_y, bool& initialized)
        {
            if (!initialized) {
                min_x = max_x = point.x;
                min_y = max_y = point.y;
                initialized = true;
                return;
            }
            if (point.x < min_x) min_x = point.x;
            if (point.x > max_x) max_x = point.x;
            if (point.y < min_y) min_y = point.y;
            if (point.y > max_y) max_y = point.y;
        }

    }

    // Вход: вид поверхности, углы камеры, прямоугольник окна и контекст рисования dc.
    // Порядок: 3D-сетка → глубина и сортировка → 2D-проекция → масштаб → заливка.
    void CPlot3D::Draw(HDC dc, const RECT& window_rect, SurfaceKind kind,
        double azimuth_degrees, double zenith_degrees) const
    {
        double x_min = -5.0;
        double x_max = 5.0;
        double y_min = -5.0;
        double y_max = 5.0;
        COLORREF color = RGB(105, 168, 235);
        if (kind == SurfaceKind::UpperHemisphere) {
            x_min = -3.0;
            x_max = 3.0;
            y_min = -3.0;
            y_max = 3.0;
            color = RGB(104, 190, 130);
        }
        else if (kind == SurfaceKind::HyperbolicParaboloid) {
            color = RGB(222, 148, 95);
        }

        // 1. Строим сетку по x и y с шагом 0.25: считаем высоты и собираем треугольники.
        std::vector<Triangle> triangles = BuildSurface(kind, x_min, x_max, y_min, y_max, 0.25);

        // 2. Сортируем треугольники по глубине относительно камеры: от дальних к ближним.
        SortFarToNear(triangles, CameraDirection(azimuth_degrees, zenith_degrees));
        if (triangles.empty()) {
            return;
        }

        // 3. Проецируем каждую из трёх вершин на оси «вправо» и «вверх» камеры.
        // Это ещё не пиксели. Складываем 2D-треугольники в том же порядке и ищем границы рисунка.
        std::vector<ScreenTriangle> screen_triangles;
        screen_triangles.reserve(triangles.size());
        double min_x = 0.0;
        double max_x = 0.0;
        double min_y = 0.0;
        double max_y = 0.0;
        bool initialized = false;
        for (const Triangle& triangle : triangles) {
            const ScreenTriangle screen{ {
                ProjectPoint(triangle.p0, azimuth_degrees, zenith_degrees),
                ProjectPoint(triangle.p1, azimuth_degrees, zenith_degrees),
                ProjectPoint(triangle.p2, azimuth_degrees, zenith_degrees)
            } };
            for (const auto& point : screen.points) {
                include_point(point, min_x, max_x, min_y, max_y, initialized);
            }
            screen_triangles.push_back(screen);
        }

        // 4. Подбираем один масштаб по обеим осям, чтобы рисунок влез в окно без растяжения.
        const int margin = 36;
        const LONG available_width = window_rect.right - window_rect.left - 2 * margin;
        const LONG available_height = window_rect.bottom - window_rect.top - 2 * margin;
        const double span_x = max_x - min_x;
        const double span_y = max_y - min_y;
        if (available_width <= 0 || available_height <= 0 || span_x <= 0.0 || span_y <= 0.0) {
            return;
        }
        double scale = static_cast<double>(available_width) / span_x;
        const double scale_y = static_cast<double>(available_height) / span_y;
        if (scale_y < scale) scale = scale_y;
        scale *= 0.9;
        const double center_x = (min_x + max_x) * 0.5;
        const double center_y = (min_y + max_y) * 0.5;
        const double pixel_center_x = (window_rect.left + window_rect.right) * 0.5;
        const double pixel_center_y = (window_rect.top + window_rect.bottom) * 0.5;

        // 5а. Готовим инструменты Windows GDI: перо рисует тёмные рёбра,
        // кисть закрашивает внутренность цветом выбранной поверхности.
        const int saved = SaveDC(dc);
        if (saved == 0) return;
        SelectObject(dc, GetStockObject(DC_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCPenColor(dc, RGB(30, 45, 60));
        SetDCBrushColor(dc, color);
        // 5б. Внешний цикл берёт один треугольник из уже отсортированного списка.
        // Внутренний цикл переводит его три вершины в пиксели и заполняет pixels[0..2].
        for (const ScreenTriangle& triangle : screen_triangles) {
            POINT pixels[3];
            for (int i = 0; i < 3; ++i) {
                const auto& p = triangle.points[i];
                // Сначала берём смещение от центра рисунка (p.x - center_x, p.y - center_y).
                // Умножаем его на scale и откладываем от центра окна. Y вычитаем,
                // потому что в проекции он растёт вверх, а в пикселях окна — вниз.
                // lround округляет результат до целых координат пикселя.
                pixels[i] = { std::lround(pixel_center_x + (p.x - center_x) * scale),
                             std::lround(pixel_center_y - (p.y - center_y) * scale) };
            }
            // 5в. Polygon получает три готовые точки: проводит рёбра 0→1→2→0 и заливает их изнутри.
            // Глубины в pixels нет: GDI просто рисует поверх того, что уже в окне.
            // Дальний треугольник попадает сюда первым, ближний — позже и закрывает его при перекрытии.
            Polygon(dc, pixels, 3);
        }
        // 5г. Возвращаем прежние настройки контекста рисования.
        RestoreDC(dc, saved);
    }

}
