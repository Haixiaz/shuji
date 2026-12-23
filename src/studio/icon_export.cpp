// 「枢机」原生程序图标生成器：Direct2D 矢量绘制 → WIC PNG → 多尺寸 .ico（16 ~ 256）
// 纯 Windows 原生（D2D1 + WIC），供 res/shuji.rc 嵌入 shujid / shuji-studio / shuji-tide。
#include "icon_export.hpp"
#include <d2d1_1.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <shlwapi.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <vector>

#pragma comment(lib, "shlwapi.lib")

namespace shuji {

namespace {

using Microsoft::WRL::ComPtr;

D2D1_COLOR_F c8(uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) {
    return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

ComPtr<ID2D1PathGeometry> rounded_tile(ID2D1Factory1* fac, float x0, float y0, float x1, float y1, float r) {
    ComPtr<ID2D1RoundedRectangleGeometry> rr;
    fac->CreateRoundedRectangleGeometry(D2D1::RoundedRect(D2D1::RectF(x0, y0, x1, y1), r, r), &rr);
    ComPtr<ID2D1PathGeometry> pg;
    fac->CreatePathGeometry(&pg);
    ComPtr<ID2D1GeometrySink> sk;
    pg->Open(&sk);
    rr->Simplify(D2D1_GEOMETRY_SIMPLIFICATION_OPTION_CUBICS_AND_LINES, nullptr, sk.Get());
    sk->Close();
    return pg;
}

void fill_radial(ID2D1RenderTarget* rt, float cx, float cy, float rx, float ry, D2D1_COLOR_F core) {
    D2D1_GRADIENT_STOP gs[2] = { { 0.0f, core }, { 1.0f, D2D1::ColorF(core.r, core.g, core.b, 0.0f) } };
    ComPtr<ID2D1GradientStopCollection> sc;
    ComPtr<ID2D1RadialGradientBrush> rb;
    rt->CreateGradientStopCollection(gs, 2, &sc);
    rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(cx, cy), D2D1::Point2F(0, 0), rx, ry), sc.Get(), &rb);
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rx, ry), rb.Get());
}

// 四芒星（与客户端左上角「枢机」星徽同构）
ComPtr<ID2D1PathGeometry> four_point_star(ID2D1Factory1* fac, float cx, float cy, float r, float waist) {
    ComPtr<ID2D1PathGeometry> geo;
    fac->CreatePathGeometry(&geo);
    ComPtr<ID2D1GeometrySink> sk;
    geo->Open(&sk);
    float ir = r * waist;
    sk->BeginFigure(D2D1::Point2F(cx, cy - r), D2D1_FIGURE_BEGIN_FILLED);
    // 微内凹贝塞尔腰线，比直线星形更通透
    auto curve_to = [&](D2D1_POINT_2F ctrl, D2D1_POINT_2F end) {
        sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment(ctrl, end));
    };
    curve_to({ cx + ir, cy - ir }, { cx + r, cy });
    curve_to({ cx + ir, cy + ir }, { cx, cy + r });
    curve_to({ cx - ir, cy + ir }, { cx - r, cy });
    curve_to({ cx - ir, cy - ir }, { cx, cy - r });
    sk->EndFigure(D2D1_FIGURE_END_CLOSED);
    sk->Close();
    return geo;
}

void draw_emblem_icon(ID2D1Factory1* fac, ID2D1RenderTarget* rt, float S) {
    const bool tiny = S <= 24.0f;
    const bool compact = S <= 48.0f;
    rt->Clear(D2D1::ColorF(0, 0, 0, 0));

    // 1. 黑曜深空圆角底板（深海夜蓝渐变）
    float pad = tiny ? 0.5f : S * 0.035f;
    float rad = S * 0.225f;
    auto tile = rounded_tile(fac, pad, pad, S - pad, S - pad, rad);
    {
        D2D1_GRADIENT_STOP gs[3] = { { 0.0f, c8(4, 9, 22) }, { 0.62f, c8(7, 22, 46) }, { 1.0f, c8(12, 42, 78) } };
        ComPtr<ID2D1GradientStopCollection> sc;
        ComPtr<ID2D1LinearGradientBrush> br;
        rt->CreateGradientStopCollection(gs, 3, &sc);
        rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, pad), D2D1::Point2F(0, S - pad)), sc.Get(), &br);
        rt->FillGeometry(tile.Get(), br.Get());
    }

    // 2. 底板内：地平线晨昏光弧 + 星海微光（裁切在圆角内）
    ComPtr<ID2D1Layer> layer;
    rt->CreateLayer(&layer);
    rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), tile.Get()), layer.Get());
    if (!tiny) {
        fill_radial(rt, S * 0.5f, S * 1.02f, S * 0.78f, S * 0.40f, c8(70, 160, 236, 0.40f));
        ComPtr<ID2D1PathGeometry> arc;
        fac->CreatePathGeometry(&arc);
        ComPtr<ID2D1GeometrySink> sk;
        arc->Open(&sk);
        sk->BeginFigure(D2D1::Point2F(-S * 0.05f, S * 0.95f), D2D1_FIGURE_BEGIN_HOLLOW);
        sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(S * 0.5f, S * 0.66f), D2D1::Point2F(S * 1.05f, S * 0.95f)));
        sk->EndFigure(D2D1_FIGURE_END_OPEN);
        sk->Close();
        D2D1_GRADIENT_STOP ag[3] = { { 0.0f, c8(120, 200, 255, 0.0f) }, { 0.5f, c8(226, 244, 255, 0.85f) }, { 1.0f, c8(120, 200, 255, 0.0f) } };
        ComPtr<ID2D1GradientStopCollection> asc;
        ComPtr<ID2D1LinearGradientBrush> abr;
        rt->CreateGradientStopCollection(ag, 3, &asc);
        rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, 0), D2D1::Point2F(S, 0)), asc.Get(), &abr);
        rt->DrawGeometry(arc.Get(), abr.Get(), std::max(0.8f, S * 0.012f));
        if (!compact) {
            const float dots[6][3] = { { 0.20f, 0.20f, 0.010f }, { 0.78f, 0.16f, 0.008f }, { 0.86f, 0.40f, 0.007f },
                                       { 0.14f, 0.52f, 0.007f }, { 0.64f, 0.10f, 0.006f }, { 0.32f, 0.12f, 0.005f } };
            ComPtr<ID2D1SolidColorBrush> db;
            rt->CreateSolidColorBrush(c8(210, 236, 255, 0.70f), &db);
            for (const auto& d : dots) rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(S * d[0], S * d[1]), S * d[2], S * d[2]), db.Get());
        }
    }
    rt->PopLayer();

    // 3. 星徽：-24° 倾斜细光学星轨环 + 纤锐四芒主星（与界面左上角「枢机」图标一致）
    const float cx = S * 0.5f, cy = S * (tiny ? 0.5f : 0.475f);
    D2D1_MATRIX_3X2_F prev;
    rt->GetTransform(&prev);
    rt->SetTransform(D2D1::Matrix3x2F::Rotation(-24.0f, D2D1::Point2F(cx, cy)) * prev);
    {
        D2D1_GRADIENT_STOP rg[3] = {
            { 0.0f, c8(102, 198, 255, tiny ? 0.80f : 0.52f) },
            { 0.5f, c8(236, 248, 255, 0.96f) },
            { 1.0f, c8(244, 212, 174, tiny ? 0.86f : 0.72f) }
        };
        ComPtr<ID2D1GradientStopCollection> rsc;
        ComPtr<ID2D1LinearGradientBrush> rbr;
        rt->CreateGradientStopCollection(rg, 3, &rsc);
        float rx = S * (tiny ? 0.40f : 0.365f);
        rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(cx - rx, cy), D2D1::Point2F(cx + rx, cy)), rsc.Get(), &rbr);
        rt->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rx, rx * 0.43f), rbr.Get(), std::max(tiny ? 1.15f : 1.0f, S * 0.024f));
    }
    rt->SetTransform(prev);

    if (!tiny) fill_radial(rt, cx, cy, S * 0.30f, S * 0.30f, c8(170, 224, 255, 0.36f));
    auto star = four_point_star(fac, cx, cy, S * (tiny ? 0.39f : 0.335f), tiny ? 0.14f : 0.075f);
    {
        D2D1_GRADIENT_STOP sg[2] = { { 0.0f, c8(255, 255, 255) }, { 1.0f, c8(184, 226, 255) } };
        ComPtr<ID2D1GradientStopCollection> ssc;
        ComPtr<ID2D1RadialGradientBrush> sbr;
        rt->CreateGradientStopCollection(sg, 2, &ssc);
        rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(cx, cy), D2D1::Point2F(0, 0), S * 0.335f, S * 0.335f), ssc.Get(), &sbr);
        rt->FillGeometry(star.Get(), sbr.Get());
    }
    if (!tiny) {
        fill_radial(rt, cx, cy, S * 0.075f, S * 0.075f, c8(255, 255, 255, 0.90f));
    }

    // 4. 极细内光边，保证浅色任务栏上的清晰轮廓
    ComPtr<ID2D1SolidColorBrush> edge;
    rt->CreateSolidColorBrush(c8(156, 214, 255, 0.22f), &edge);
    rt->DrawGeometry(tile.Get(), edge.Get(), std::max(0.6f, S * 0.006f));
}

bool render_png(ID2D1Factory1* fac, IWICImagingFactory* wic, UINT size, std::vector<uint8_t>& png_out) {
    ComPtr<IWICBitmap> bmp;
    if (FAILED(wic->CreateBitmap(size, size, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp))) return false;
    D2D1_RENDER_TARGET_PROPERTIES rtp = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    ComPtr<ID2D1RenderTarget> rt;
    if (FAILED(fac->CreateWicBitmapRenderTarget(bmp.Get(), rtp, &rt))) return false;
    rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    rt->BeginDraw();
    draw_emblem_icon(fac, rt.Get(), static_cast<float>(size));
    if (FAILED(rt->EndDraw())) return false;

    ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(&conv))) return false;
    if (FAILED(conv->Initialize(bmp.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return false;

    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(nullptr, 0));
    if (!stream) return false;
    ComPtr<IWICBitmapEncoder> enc;
    if (FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc))) return false;
    if (FAILED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache))) return false;
    ComPtr<IWICBitmapFrameEncode> frame;
    if (FAILED(enc->CreateNewFrame(&frame, nullptr))) return false;
    if (FAILED(frame->Initialize(nullptr))) return false;
    frame->SetSize(size, size);
    WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
    frame->SetPixelFormat(&pf);
    if (FAILED(frame->WriteSource(conv.Get(), nullptr))) return false;
    if (FAILED(frame->Commit()) || FAILED(enc->Commit())) return false;

    STATSTG stg{};
    stream->Stat(&stg, STATFLAG_NONAME);
    png_out.resize(static_cast<size_t>(stg.cbSize.QuadPart));
    LARGE_INTEGER zero{};
    stream->Seek(zero, STREAM_SEEK_SET, nullptr);
    ULONG rd = 0;
    stream->Read(png_out.data(), static_cast<ULONG>(png_out.size()), &rd);
    return rd == png_out.size();
}

} // namespace

bool export_brand_icon(const std::wstring& ico_path, const std::wstring& preview_png_path) {
    ComPtr<ID2D1Factory1> fac;
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), nullptr, reinterpret_cast<void**>(fac.GetAddressOf())))) return false;
    ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return false;

    const UINT sizes[] = { 16, 20, 24, 32, 40, 48, 64, 96, 128, 256 };
    std::vector<std::vector<uint8_t>> pngs;
    for (UINT s : sizes) {
        std::vector<uint8_t> p;
        if (!render_png(fac.Get(), wic.Get(), s, p)) return false;
        pngs.push_back(std::move(p));
    }

    // ICO: ICONDIR + N × ICONDIRENTRY + PNG payloads (Vista+ PNG-compressed entries)
    const uint16_t count = static_cast<uint16_t>(std::size(sizes));
    std::vector<uint8_t> ico;
    auto put16 = [&](uint16_t v) { ico.push_back(static_cast<uint8_t>(v & 0xFF)); ico.push_back(static_cast<uint8_t>(v >> 8)); };
    auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) ico.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF)); };
    put16(0); put16(1); put16(count);
    uint32_t offset = 6u + 16u * count;
    for (size_t i = 0; i < pngs.size(); ++i) {
        uint8_t dim = sizes[i] >= 256 ? 0 : static_cast<uint8_t>(sizes[i]);
        ico.push_back(dim); ico.push_back(dim); ico.push_back(0); ico.push_back(0);
        put16(1); put16(32);
        put32(static_cast<uint32_t>(pngs[i].size()));
        put32(offset);
        offset += static_cast<uint32_t>(pngs[i].size());
    }
    for (const auto& p : pngs) ico.insert(ico.end(), p.begin(), p.end());

    {
        std::ofstream o(ico_path, std::ios::binary | std::ios::trunc);
        if (!o) return false;
        o.write(reinterpret_cast<const char*>(ico.data()), static_cast<std::streamsize>(ico.size()));
    }
    if (!preview_png_path.empty()) {
        std::vector<uint8_t> big;
        if (render_png(fac.Get(), wic.Get(), 1024, big)) {
            std::ofstream o(preview_png_path, std::ios::binary | std::ios::trunc);
            o.write(reinterpret_cast<const char*>(big.data()), static_cast<std::streamsize>(big.size()));
        }
    }
    return true;
}

} // namespace shuji
