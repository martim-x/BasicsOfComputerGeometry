#include "SphereRenderer.h"
#include "SphereFrame.h"

void DrawLightSphere(CDC& dc, double Radius, CMatrix& PView, CMatrix& PSourceLight,
                     CRect RW, COLORREF Color, int Index)
{
    const int width = RW.Width(), height = RW.Height();
    if (width <= 0 || height <= 0 || !(Radius > 0.0) || (Index != 0 && Index != 1)) return;

    const lab10::SphereScene scene{
        Radius, {PView(0), PView(1), PView(2)},
        {PSourceLight(0), PSourceLight(1), PSourceLight(2)},
        {GetRValue(Color), GetGValue(Color), GetBValue(Color)},
        Index == 0 ? lab10::LightingModel::Diffuse : lab10::LightingModel::Specular
    };
    // Сохраняем один кадр между вызовами функции из задания.
    static thread_local lab10::SphereFrame frame;
    frame.update(width, height, scene);

    // Отрицательная высота означает, что первая строка буфера находится сверху.
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    ::SetDIBitsToDevice(dc.GetSafeHdc(), RW.left, RW.top, width, height, 0, 0, 0, height,
                        frame.pixels().data(), &info, DIB_RGB_COLORS);
}
