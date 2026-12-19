#include "../SphereFrame.h"

#include <cassert>
#include <cstdio>
#include <utility>

using namespace lab10;

// Внутри силуэта не должно быть просветов, снаружи – выступающих точек.
static void check_disk(const SphereFrame& frame, int width, int height)
{
    const auto& pixels = frame.pixels();
    assert(pixels.size() == static_cast<std::size_t>(width) * height);
    const double radius = (width < height ? width : height) * 0.5 - 24.0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const double dx = x - width * 0.5;
            const double dy = y - height * 0.5;
            const bool inside = radius > 0 && dx * dx + dy * dy <= radius * radius;
            assert((pixels[static_cast<std::size_t>(y) * width + x] != 0xffffffu) == inside);
        }
    }
}

int main()
{
    SphereFrame frame;
    SphereScene scene{2.0, {15, 30, 60}, {10, 45, 45}, {255, 26, 26}, LightingModel::Specular};
    for (auto mode : {LightingModel::Diffuse, LightingModel::Specular}) {
        scene.model = mode;
        for (auto size : {std::pair<int, int>{3018, 1704}, {1024, 768}, {401, 599}, {48, 48}}) {
            assert(frame.update(size.first, size.second, scene));
            check_disk(frame, size.first, size.second);
            assert(!frame.update(size.first, size.second, scene));
        }
    }
    // В формате DIB красный канал хранится в старшем из трёх цветовых байтов.
    scene.camera = {15, 0, 0};
    scene.light = {10, 0, 0};
    scene.color = {255, 0, 0};
    assert(frame.update(512, 512, scene));
    assert(frame.pixels()[256 * 512 + 256] == 0xcc0000u);
    scene.color = {0, 0, 255};
    assert(frame.update(512, 512, scene));
    assert(frame.pixels()[256 * 512 + 256] == 0x0000ccu);
    auto last = frame.pixels();
    auto changed = [&] {
        assert(frame.update(512, 512, scene));
        assert(last != frame.pixels());
        last = frame.pixels();
        assert(!frame.update(512, 512, scene));
    };
    scene.light.zenith = 35; changed();
    scene.camera.zenith = 85; changed();
    scene.camera.azimuth = 60; changed();
    scene.camera.radius = 3; changed();
    scene.model = LightingModel::Diffuse; changed();
    scene.light.azimuth = 90; changed();
    scene.light.radius = 5; changed();
    scene.radius = 1; changed();
    check_disk(frame, 512, 512);
    std::puts("Sphere frame: coverage, color, cache and invalidation PASS");
}
