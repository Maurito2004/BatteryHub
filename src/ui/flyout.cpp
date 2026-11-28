#include "flyout.h"

#include <objidl.h>
#include <gdiplus.h>

#include <algorithm>
#include <memory>

#include "icon_renderer.h"

namespace bh {

using namespace Gdiplus;

namespace {

constexpr wchar_t kFlyoutClass[] = L"BatteryHub.Flyout";
constexpr UINT_PTR TIMER_FADE = 1;
constexpr int kFadeInMs = 140, kFadeOutMs = 90;

Color C(COLORREF c, BYTE a = 255) { return Color(a, GetRValue(c), GetGValue(c), GetBValue(c)); }

void RoundRect(GraphicsPath& p, REAL x, REAL y, REAL w, REAL h, REAL r) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    if (r <= 0) {
        p.AddRectangle(RectF(x, y, w, h));
        return;
    }
    p.AddArc(x, y, 2 * r, 2 * r, 180, 90);
    p.AddArc(x + w - 2 * r, y, 2 * r, 2 * r, 270, 90);
    p.AddArc(x + w - 2 * r, y + h - 2 * r, 2 * r, 2 * r, 0, 90);
    p.AddArc(x, y + h - 2 * r, 2 * r, 2 * r, 90, 90);
    p.CloseFigure();
}

std::unique_ptr<FontFamily> Family(std::initializer_list<const wchar_t*> names) {
    for (const wchar_t* n : names) {
        auto f = std::make_unique<FontFamily>(n);
        if (f->GetLastStatus() == Ok && f->IsAvailable()) return f;
    }
    return std::make_unique<FontFamily>(L"Arial");
}

REAL TextWidth(Graphics& g, const std::wstring& s, const Font& f, const StringFormat& fmt) {
    RectF b;
    g.MeasureString(s.c_str(), -1, &f, PointF(0, 0), &fmt, &b);
    return b.Width;
}

struct Theme {
    Color bg, border, text, text2, track, panel, grid;
};

Theme ThemeFor(bool light) {
    if (light)
        return {Color(250, 249, 249, 251), Color(40, 0, 0, 0), Color(255, 26, 26, 28), Color(255, 96, 96, 102),
                Color(24, 0, 0, 0), Color(10, 0, 0, 0), Color(22, 0, 0, 0)};
    return {Color(250, 30, 31, 34), Color(30, 255, 255, 255), Color(255, 242, 242, 244), Color(255, 160, 162, 170),
            Color(26, 255, 255, 255), Color(9, 255, 255, 255), Color(18, 255, 255, 255)};
}

// Renders the whole card (with its soft shadow margin) into a premultiplied DIB.
HBITMAP RenderCard(const FlyoutData& d, int dpi, int* outW, int* outH) {
    const REAL k = dpi / 96.0f;
    const REAL M = 16 * k;  // shadow margin around the card
    const REAL W = 316 * k, pad = 18 * k, tile = 38 * k;
    const REAL chartH = 92 * k;
    const Theme th = ThemeFor(d.light);
    const Color accent = C(d.light ? d.accent.onLight : d.accent.main);
    const Color red = d.light ? Color(255, 196, 43, 28) : Color(255, 255, 99, 88);
    const Color green = d.light ? Color(255, 16, 124, 16) : Color(255, 108, 203, 95);

    auto ui = Family({L"Segoe UI Variable Text", L"Segoe UI"});
    auto uiSemi = Family({L"Segoe UI Variable Text Semibold", L"Segoe UI Semibold", L"Segoe UI"});
    auto uiLight = Family({L"Segoe UI Variable Display Light", L"Segoe UI Light", L"Segoe UI"});
    auto icons = Family({L"Segoe Fluent Icons", L"Segoe MDL2 Assets"});
    Font fTitle(uiSemi.get(), 14.5f * k, FontStyleRegular, UnitPixel);
    Font fSub(ui.get(), 12 * k, FontStyleRegular, UnitPixel);
    Font fChip(uiSemi.get(), 11 * k, FontStyleRegular, UnitPixel);
    Font fBig(uiLight.get(), 44 * k, FontStyleRegular, UnitPixel);
    Font fPct(uiLight.get(), 22 * k, FontStyleRegular, UnitPixel);
    Font fEst(uiSemi.get(), 15 * k, FontStyleRegular, UnitPixel);
    Font fSmall(ui.get(), 11.5f * k, FontStyleRegular, UnitPixel);
    Font fGlyph(icons.get(), 18 * k, FontStyleRegular, UnitPixel);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(fmt.GetFormatFlags() | StringFormatFlagsNoWrap | StringFormatFlagsMeasureTrailingSpaces);

    REAL cardH = d.simple ? pad + tile + pad : pad + tile + 18 * k + 50 * k + 8 * k + 16 * k + 18 * k + chartH +
                                                   6 * k + 15 * k + pad;
    const int bw = (int)(W + 2 * M + 0.99f), bh = (int)(cardH + 2 * M + 0.99f);
    Bitmap bmp(bw, bh, PixelFormat32bppPARGB);
    Graphics g(&bmp);
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);

    // Soft shadow: stacked, expanding translucent plates.
    for (int i = 8; i >= 1; --i) {
        GraphicsPath sp;
        REAL e = i * 1.6f * k;
        RoundRect(sp, M - e, M - e + 3 * k, W + 2 * e, cardH + 2 * e, 10 * k + e);
        SolidBrush sb(Color((BYTE)(d.light ? 5 : 9), 0, 0, 0));
        g.FillPath(&sb, &sp);
    }

    // Card.
    GraphicsPath card;
    RoundRect(card, M, M, W, cardH, 10 * k);
    SolidBrush bg(th.bg);
    g.FillPath(&bg, &card);
    // Accent glow strip along the top edge, fading to the right (our signature).
    {
        Region clip(&card);
        g.SetClip(&clip);
        LinearGradientBrush strip(PointF(M, 0), PointF(M + W * 0.75f, 0), C(d.light ? d.accent.onLight : d.accent.main),
                                  Color(0, GetRValue(d.accent.main), GetGValue(d.accent.main), GetBValue(d.accent.main)));
        g.FillRectangle(&strip, RectF(M, M, W * 0.75f, 3 * k));  // gradients tile past their end point
        LinearGradientBrush glow(PointF(0, M), PointF(0, M + 46 * k),
                                 Color((BYTE)(d.light ? 18 : 26), GetRValue(d.accent.main), GetGValue(d.accent.main),
                                       GetBValue(d.accent.main)),
                                 Color(0, GetRValue(d.accent.main), GetGValue(d.accent.main), GetBValue(d.accent.main)));
        g.FillRectangle(&glow, RectF(M, M, W, 46 * k));
        g.ResetClip();
    }
    Pen border(th.border, 1 * k);
    g.DrawPath(&border, &card);

    const REAL x0 = M + pad, x1 = M + W - pad;
    REAL y = M + pad;

    // Header: tinted tile with the device glyph, name, connection, status chip.
    {
        GraphicsPath tp;
        RoundRect(tp, x0, y, tile, tile, 9 * k);
        Color tileFill = d.accent.solidTile ? C(d.accent.main)
                                            : C(d.light ? d.accent.onLight : d.accent.main, d.light ? 30 : 44);
        SolidBrush tb(tileFill);
        g.FillPath(&tb, &tp);
        if (d.accent.solidTile) {  // AULA: yellow tile, black ring + glyph
            Pen ring(Color(255, 18, 18, 18), 1.2f * k);
            g.DrawPath(&ring, &tp);
        }
        Color glyphCol = d.accent.solidTile ? C(d.accent.deep) : accent;
        SolidBrush gb(glyphCol);
        const wchar_t* glyph = d.simple ? L"\xE83F" : DeviceGlyph(d.kind);
        RectF gr;
        g.MeasureString(glyph, -1, &fGlyph, PointF(0, 0), &fmt, &gr);
        g.DrawString(glyph, -1, &fGlyph, PointF(x0 + (tile - gr.Width) / 2, y + (tile - gr.Height) / 2), &fmt, &gb);

        // Status chip (right).
        std::wstring chip;
        Color chipCol = th.text2;
        if (!d.simple) {
            if (d.full) chip = L"Cargada", chipCol = green;
            else if (d.charging) chip = L"Cargando", chipCol = green;
            else if (d.stale) chip = L"En reposo";
            else if (d.low) chip = L"Batería baja", chipCol = red;
            else chip = L"En uso", chipCol = accent;
        }
        REAL chipW = 0;
        if (!chip.empty()) {
            REAL tw = TextWidth(g, chip, fChip, fmt);
            chipW = tw + 18 * k;
            REAL ch = 20 * k, cy = y + 1 * k;
            GraphicsPath cp;
            RoundRect(cp, x1 - chipW, cy, chipW, ch, ch / 2);
            SolidBrush cbg(Color((BYTE)(d.light ? 26 : 38), chipCol.GetR(), chipCol.GetG(), chipCol.GetB()));
            g.FillPath(&cbg, &cp);
            SolidBrush ct(chipCol);
            RectF cr;
            g.MeasureString(chip.c_str(), -1, &fChip, PointF(0, 0), &fmt, &cr);
            g.DrawString(chip.c_str(), -1, &fChip, PointF(x1 - chipW + 9 * k, cy + (ch - cr.Height) / 2), &fmt, &ct);
        }

        // Name + subtitle, ellipsized before the chip.
        REAL tx = x0 + tile + 12 * k, tmax = x1 - tx - (chipW ? chipW + 8 * k : 0);
        StringFormat ell(StringFormat::GenericTypographic());
        ell.SetFormatFlags(ell.GetFormatFlags() | StringFormatFlagsNoWrap);
        ell.SetTrimming(StringTrimmingEllipsisCharacter);
        SolidBrush t1(th.text), t2(th.text2);
        g.DrawString(d.title.c_str(), -1, &fTitle, RectF(tx, y + 1 * k, tmax, 20 * k), &ell, &t1);
        REAL subMax = x1 - tx;
        g.DrawString(d.subtitle.c_str(), -1, &fSub, RectF(tx, y + 21 * k, subMax, 17 * k), &ell, &t2);
    }
    if (d.simple) goto done;
    y += tile + 18 * k;

    // Big percentage + time-left block.
    {
        SolidBrush t2(th.text2);
        std::wstring num = d.percent >= 0 ? std::to_wstring(d.percent) : L"--";
        RectF nb;
        g.MeasureString(num.c_str(), -1, &fBig, PointF(0, 0), &fmt, &nb);
        REAL ny = y - 6 * k;
        SolidBrush numBrush(d.low && !d.charging ? red : th.text);
        g.DrawString(num.c_str(), -1, &fBig, PointF(x0 - 2 * k, ny), &fmt, &numBrush);
        if (d.percent >= 0)
            g.DrawString(L"%", -1, &fPct, PointF(x0 + nb.Width, ny + nb.Height - 30 * k), &fmt, &t2);

        std::wstring big, note;
        if (d.full) big = L"Completa", note = L"conectada a la corriente";
        else if (d.charging) big = L"Cargando", note = L"conectada a la corriente";
        else if (d.est.ok) big = FormatDuration(d.est.hoursLeft), note = L"hasta descargarse (aprox.)";
        else if (d.stale) big = L"Sin señal", note = L"último valor conocido";
        else big = L"Calculando…", note = L"se estima tras un rato de uso";
        REAL bwid = TextWidth(g, big, fEst, fmt), swid = TextWidth(g, note, fSmall, fmt);
        SolidBrush bigBrush(d.charging || d.full ? green : th.text);
        g.DrawString(big.c_str(), -1, &fEst, PointF(x1 - bwid, y + 6 * k), &fmt, &bigBrush);
        g.DrawString(note.c_str(), -1, &fSmall, PointF(x1 - swid, y + 27 * k), &fmt, &t2);
    }
    y += 50 * k + 8 * k;

    // Level bar with a tick at the low-battery threshold.
    {
        const REAL bh2 = 8 * k, bwid = x1 - x0;
        GraphicsPath track;
        RoundRect(track, x0, y, bwid, bh2, bh2 / 2);
        SolidBrush tr(th.track);
        g.FillPath(&tr, &track);
        int p = d.percent < 0 ? 0 : (d.percent > 100 ? 100 : d.percent);
        if (p > 0) {
            REAL fw = bwid * p / 100.0f;
            if (fw < bh2) fw = bh2;
            GraphicsPath fill;
            RoundRect(fill, x0, y, fw, bh2, bh2 / 2);
            if (d.low && !d.charging) {
                SolidBrush rb(red);
                g.FillPath(&rb, &fill);
            } else if (d.stale) {
                SolidBrush sb(Color(120, accent.GetR(), accent.GetG(), accent.GetB()));
                g.FillPath(&sb, &fill);
            } else {
                Color from = d.accent.solidTile ? Color(255, 214, 150, 0) : C(d.light ? d.accent.onLight : d.accent.deep);
                if (!d.light && !d.accent.solidTile)  // lift the deep tone so the bar never looks empty
                    from = Color(255, (BYTE)((from.GetR() + accent.GetR()) / 2), (BYTE)((from.GetG() + accent.GetG()) / 2),
                                 (BYTE)((from.GetB() + accent.GetB()) / 2));
                LinearGradientBrush lb(PointF(x0 - 1, 0), PointF(x0 + fw + 1, 0), from, accent);
                g.FillPath(&lb, &fill);
            }
        }
        REAL tx = x0 + bwid * d.lowThreshold / 100.0f;
        SolidBrush tick(Color(150, red.GetR(), red.GetG(), red.GetB()));
        g.FillRectangle(&tick, RectF(tx - 0.75f * k, y - 3 * k, 1.5f * k, bh2 + 6 * k));
    }
    y += 8 * k + 16 * k;

    // Chart: last 24 h on the left, the forecast to empty on the right.
    {
        SolidBrush t2(th.text2);
        const bool forecast = d.est.ok && !d.stale;
        g.DrawString(forecast ? L"Últimas 24 horas y previsión" : L"Últimas 24 horas", -1, &fSub, PointF(x0, y), &fmt,
                     &t2);
        y += 18 * k;

        const REAL cx0 = x0, cx1 = x1, cy0 = y, cy1 = y + chartH;
        GraphicsPath panel;
        RoundRect(panel, cx0, cy0, cx1 - cx0, chartH, 8 * k);
        SolidBrush pb(th.panel);
        g.FillPath(&pb, &panel);

        const REAL ix0 = cx0 + 8 * k, ix1 = cx1 - 8 * k, iy0 = cy0 + 10 * k, iy1 = cy1 - 8 * k;
        auto Y = [&](double pct) { return (REAL)(iy1 - (iy1 - iy0) * pct / 100.0); };
        // Low zone + grid.
        SolidBrush lowZone(Color((BYTE)(d.light ? 14 : 18), red.GetR(), red.GetG(), red.GetB()));
        g.FillRectangle(&lowZone, RectF(ix0, Y(d.lowThreshold), ix1 - ix0, iy1 - Y(d.lowThreshold)));
        Pen grid(th.grid, 1 * k);
        grid.SetDashStyle(DashStyleDot);
        for (int pct : {100, 50, 0}) g.DrawLine(&grid, ix0, Y(pct), ix1, Y(pct));

        const REAL nowX = forecast ? ix0 + (ix1 - ix0) * 0.66f : ix1;
        const uint32_t now = UnixNow(), from = now - 24u * 3600;
        auto X = [&](uint32_t t) {
            double f = t <= from ? 0.0 : (double)(t - from) / (24.0 * 3600);
            if (f > 1) f = 1;
            return (REAL)(ix0 + (nowX - ix0) * f);
        };

        // History segments (break on gaps: the device was away / off).
        std::vector<std::vector<PointF>> segs;
        const auto& h = d.hist;
        size_t first = 0;
        while (first < h.size() && h[first].t < from) ++first;
        if (first > 0) --first;  // carry the level from just before the window
        for (size_t i = first; i < h.size(); ++i) {
            bool gap = i == first || h[i].t - h[i - 1].t > 3u * 3600;
            if (gap) segs.emplace_back();
            if (!gap && !segs.back().empty()) {  // step: level holds until the next reading
                segs.back().push_back(PointF(X(h[i].t), segs.back().back().Y));
            }
            segs.back().push_back(PointF(X(h[i].t), Y(h[i].pct)));
        }
        if (!h.empty() && !d.stale && d.percent >= 0 && now - h.back().t <= 3u * 3600 && !segs.empty()) {
            segs.back().push_back(PointF(nowX, segs.back().back().Y));
            segs.back().push_back(PointF(nowX, Y(d.percent)));
        }
        Pen line(accent, 2 * k);
        line.SetLineJoin(LineJoinRound);
        line.SetStartCap(LineCapRound);
        line.SetEndCap(LineCapRound);
        bool any = false;
        for (auto& s : segs) {
            if (s.empty()) continue;
            any = true;
            if (s.size() == 1) {
                SolidBrush dot(accent);
                g.FillEllipse(&dot, s[0].X - 2 * k, s[0].Y - 2 * k, 4 * k, 4 * k);
                continue;
            }
            GraphicsPath area;
            area.AddLines(s.data(), (INT)s.size());
            area.AddLine(s.back(), PointF(s.back().X, iy1));
            area.AddLine(PointF(s.back().X, iy1), PointF(s.front().X, iy1));
            area.CloseFigure();
            LinearGradientBrush ab(PointF(0, iy0 - 1), PointF(0, iy1 + 1),
                                   Color((BYTE)(d.light ? 60 : 80), accent.GetR(), accent.GetG(), accent.GetB()),
                                   Color(0, accent.GetR(), accent.GetG(), accent.GetB()));
            g.FillPath(&ab, &area);
            g.DrawLines(&line, s.data(), (INT)s.size());
        }
        if (!any) {
            SolidBrush t2b(th.text2);
            const wchar_t* msg = L"Sin historial todavía: se completa mientras lo usás";
            REAL mw = TextWidth(g, msg, fSmall, fmt);
            g.DrawString(msg, -1, &fSmall, PointF((cx0 + cx1 - mw) / 2, (cy0 + cy1) / 2 - 8 * k), &fmt, &t2b);
        }

        // Now marker + forecast.
        Pen nowPen(th.grid, 1 * k);
        nowPen.SetDashStyle(DashStyleDash);
        g.DrawLine(&nowPen, nowX, iy0 - 4 * k, nowX, iy1);
        if (forecast && d.percent >= 0) {
            Pen dash(accent, 2 * k);
            dash.SetDashStyle(DashStyleDash);
            dash.SetDashCap(DashCapRound);
            g.DrawLine(&dash, nowX, Y(d.percent), ix1, Y(0));
            Pen ring(accent, 1.6f * k);
            SolidBrush hole(th.bg);
            g.FillEllipse(&hole, ix1 - 3.5f * k, Y(0) - 3.5f * k, 7 * k, 7 * k);
            g.DrawEllipse(&ring, ix1 - 3.5f * k, Y(0) - 3.5f * k, 7 * k, 7 * k);
        }
        if (d.percent >= 0) {
            SolidBrush halo(th.bg), dot(d.stale ? th.text2 : accent);
            g.FillEllipse(&halo, nowX - 6 * k, Y(d.percent) - 6 * k, 12 * k, 12 * k);
            g.FillEllipse(&dot, nowX - 4 * k, Y(d.percent) - 4 * k, 8 * k, 8 * k);
        }

        // Axis labels.
        y = cy1 + 6 * k;
        g.DrawString(L"Hace 24 h", -1, &fSmall, PointF(cx0 + 2 * k, y), &fmt, &t2);
        REAL aw = TextWidth(g, L"Ahora", fSmall, fmt);
        REAL ax = forecast ? nowX - aw / 2 : cx1 - aw - 2 * k;
        g.DrawString(L"Ahora", -1, &fSmall, PointF(ax, y), &fmt, &t2);
        if (forecast) {
            std::wstring fl = FormatDuration(d.est.hoursLeft);
            REAL fw = TextWidth(g, fl, fSmall, fmt);
            SolidBrush ta(accent);
            g.DrawString(fl.c_str(), -1, &fSmall, PointF(cx1 - fw - 2 * k, y), &fmt, &ta);
        }
    }

done:
    *outW = bw;
    *outH = bh;
    BitmapData data;
    Rect all(0, 0, bw, bh);
    if (bmp.LockBits(&all, ImageLockModeRead, PixelFormat32bppPARGB, &data) != Ok) return nullptr;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = bw;
    bi.bmiHeader.biHeight = -bh;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (dib)
        for (int row = 0; row < bh; ++row)
            memcpy((BYTE*)bits + row * bw * 4, (BYTE*)data.Scan0 + row * data.Stride, bw * 4);
    bmp.UnlockBits(&data);
    return dib;
}

}  // namespace

void Flyout::Show(HINSTANCE inst, const FlyoutData& d, const RECT& anchor, int dpi) {
    if (!hwnd_) {
        static bool registered = false;
        if (!registered) {
            WNDCLASSEXW wc = {sizeof(wc)};
            wc.lpfnWndProc = WndProc;
            wc.hInstance = inst;
            wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
            wc.lpszClassName = kFlyoutClass;
            RegisterClassExW(&wc);
            registered = true;
        }
        hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                                kFlyoutClass, L"BatteryHub", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
        if (!hwnd_) return;
        SetWindowLongPtrW(hwnd_, GWLP_USERDATA, (LONG_PTR)this);
    }
    int w = 0, h = 0;
    HBITMAP dib = RenderCard(d, dpi, &w, &h);
    if (!dib) return;
    if (dib_) DeleteObject(dib_);
    dib_ = dib;
    w_ = w;
    h_ = h;

    // Above the item when the taskbar is at the bottom, below it when at the top.
    const int M = MulDiv(16, dpi, 96), gap = MulDiv(8, dpi, 96), edge = MulDiv(8, dpi, 96);
    MONITORINFO mi = {sizeof(mi)};
    GetMonitorInfoW(MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST), &mi);
    const RECT& wa = mi.rcWork;
    int cardW = w - 2 * M, cardH = h - 2 * M;
    int cx = (anchor.left + anchor.right) / 2 - cardW / 2;
    if (cx + cardW > wa.right - edge) cx = wa.right - edge - cardW;
    if (cx < wa.left + edge) cx = wa.left + edge;
    above_ = anchor.top >= (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2;
    int cy = above_ ? anchor.top - gap - cardH : anchor.bottom + gap;
    if (above_ && cy + cardH > wa.bottom - gap) cy = wa.bottom - gap - cardH;
    if (!above_ && cy < wa.top + gap) cy = wa.top + gap;
    x_ = cx - M;
    y_ = cy - M;
    slide_ = MulDiv(8, dpi, 96);

    const bool sameKey = key_ == d.key;
    key_ = d.key;
    if (visible_ && !fadingOut_) {
        Present(255, 0);  // already up: redraw / move without fading
        return;
    }
    if (fadingOut_ && sameKey) {  // came back while fading out: just fade in again
        fadingOut_ = false;
    }
    visible_ = true;
    fadingOut_ = false;
    fadeStart_ = GetTickCount64();
    Present(0, slide_);
    SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetTimer(hwnd_, TIMER_FADE, 15, nullptr);
}

void Flyout::Hide() {
    if (!hwnd_ || !visible_ || fadingOut_) return;
    fadingOut_ = true;
    fadeStart_ = GetTickCount64();
    SetTimer(hwnd_, TIMER_FADE, 15, nullptr);
}

void Flyout::Destroy() {
    if (hwnd_) DestroyWindow(hwnd_);
    hwnd_ = nullptr;
    if (dib_) DeleteObject(dib_);
    dib_ = nullptr;
    visible_ = fadingOut_ = false;
    key_.clear();
}

void Flyout::Present(int alpha, int dy) {
    if (!hwnd_ || !dib_) return;
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HGDIOBJ old = SelectObject(mem, dib_);
    SIZE size = {w_, h_};
    POINT src = {0, 0};
    POINT pos = {x_, y_ + (above_ ? dy : -dy)};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, (BYTE)(alpha < 0 ? 0 : alpha > 255 ? 255 : alpha), AC_SRC_ALPHA};
    UpdateLayeredWindow(hwnd_, screen, &pos, &size, mem, &src, 0, &blend, ULW_ALPHA);
    SelectObject(mem, old);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
}

void Flyout::Tick() {
    double t = (double)(GetTickCount64() - fadeStart_);
    if (fadingOut_) {
        double f = t / kFadeOutMs;
        if (f >= 1) {
            KillTimer(hwnd_, TIMER_FADE);
            ShowWindow(hwnd_, SW_HIDE);
            visible_ = fadingOut_ = false;
            key_.clear();
            return;
        }
        Present((int)(255 * (1 - f)), (int)(slide_ * 0.5 * f));
        return;
    }
    double f = t / kFadeInMs;
    if (f >= 1) {
        KillTimer(hwnd_, TIMER_FADE);
        Present(255, 0);
        return;
    }
    double e = 1 - (1 - f) * (1 - f) * (1 - f);  // ease-out cubic
    Present((int)(255 * e), (int)(slide_ * (1 - e)));
}

LRESULT CALLBACK Flyout::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = (Flyout*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    switch (msg) {
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_TIMER:
            if (self && wp == TIMER_FADE) self->Tick();
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace bh

namespace bh {

// Dev aid (`--preview-card file.png`): sample cards (AULA, mouse, pad, headset) on
// dark and light, with synthetic history, rendered side by side.
bool RenderFlyoutPreviewPng(const wchar_t* path) {
    struct Sample { const wchar_t* id; const wchar_t* name; const wchar_t* sub; DeviceKind k; int pct; int mode; };
    // mode: 0 discharging with forecast, 1 charging, 2 asleep, 3 low
    const Sample samples[] = {
        {L"aula:fa09", L"AULA F75", L"Receptor 2.4 GHz", DeviceKind::Keyboard, 75, 0},
        {L"logi:b034:1", L"MX Master 3S", L"Receptor Logitech · 2.4 GHz", DeviceKind::Mouse, 80, 0},
        {L"xbox", L"Xbox Wireless Controller", L"Bluetooth", DeviceKind::Gamepad, 88, 1},
        {L"ps:1", L"DualSense", L"Bluetooth", DeviceKind::Gamepad, 12, 3},
        {L"hs", L"Arctis Nova 7", L"Receptor 2.4 GHz", DeviceKind::Headset, 55, 2},
    };
    const int n = (int)(sizeof(samples) / sizeof(samples[0]));
    const uint32_t now = UnixNow();
    std::vector<HBITMAP> dibs;
    std::vector<int> ws, hs;
    for (int theme = 0; theme < 2; ++theme)
        for (int i = 0; i < n; ++i) {
            const Sample& s = samples[i];
            FlyoutData f;
            f.key = s.id;
            f.title = s.name;
            f.subtitle = s.sub;
            f.kind = s.k;
            f.percent = s.pct;
            f.charging = s.mode == 1;
            f.stale = s.mode == 2;
            f.low = s.mode == 3;
            f.light = theme == 1;
            f.accent = AccentFor(s.id, s.name, s.k);
            // Synthetic day: steady drain, a 5-hour gap (switched off) in the middle.
            int start = s.mode == 1 ? 40 : s.pct + 12;
            for (int m = 24 * 60; m >= 0; m -= 30) {
                if (m < 14 * 60 && m > 9 * 60) continue;
                double f01 = 1.0 - m / (24.0 * 60);
                int p = s.mode == 1 ? (int)(start + (s.pct - start) * f01) : (int)(start - (start - s.pct) * f01 + 0.5);
                f.hist.push_back({now - (uint32_t)m * 60, (uint8_t)p, (uint8_t)(s.mode == 1 ? 1 : 0)});
            }
            f.est = EstimateRemaining(f.hist, f.percent, f.charging);
            int w = 0, h = 0;
            dibs.push_back(RenderCard(f, 120, &w, &h));
            ws.push_back(w);
            hs.push_back(h);
        }
    int cellW = 0, cellH = 0;
    for (int i = 0; i < (int)dibs.size(); ++i) {
        cellW = ws[i] > cellW ? ws[i] : cellW;
        cellH = hs[i] > cellH ? hs[i] : cellH;
    }
    Bitmap sheet(cellW * n, cellH * 2, PixelFormat32bppARGB);
    {
        Graphics g(&sheet);
        SolidBrush darkBg(Color(255, 16, 24, 40)), lightBg(Color(255, 214, 222, 235));
        g.FillRectangle(&darkBg, 0, 0, cellW * n, cellH);
        g.FillRectangle(&lightBg, 0, cellH, cellW * n, cellH);
        for (int i = 0; i < (int)dibs.size(); ++i) {
            if (!dibs[i]) continue;
            BITMAP bm;
            GetObject(dibs[i], sizeof(bm), &bm);
            Bitmap card(ws[i], hs[i], ws[i] * 4, PixelFormat32bppPARGB, (BYTE*)bm.bmBits);
            g.DrawImage(&card, (i % n) * cellW, (i / n) * cellH);
            DeleteObject(dibs[i]);
        }
    }
    const CLSID png = {0x557CF406, 0x1A04, 0x11D3, {0x9A, 0x73, 0x00, 0x00, 0xF8, 0x1E, 0xF3, 0x2E}};
    return sheet.Save(path, &png, nullptr) == Ok;
}

}  // namespace bh
