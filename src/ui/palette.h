// Per-device accent colours: the glyph on the taskbar and the hover card use them.
// AULA = yellow on black (like the real keyboard), mice = midnight blue,
// controllers = green, headsets = violet, other keyboards = teal.
#pragma once
#include <windows.h>

#include <cwctype>
#include <string>

#include "../core/device.h"

namespace bh {

struct Accent {
    COLORREF main = RGB(148, 163, 184);    // bright tone (dark backgrounds)
    COLORREF deep = RGB(51, 65, 85);       // dark tone (gradients, tile on light theme)
    COLORREF onLight = RGB(71, 85, 105);   // readable on a light taskbar / light card
    bool solidTile = false;                // AULA: solid yellow tile with a black glyph
    const wchar_t* name = L"Pizarra";
};

inline bool ContainsNoCase(const std::wstring& hay, const wchar_t* needle) {
    std::wstring h = hay, n = needle;
    for (auto& c : h) c = (wchar_t)towlower(c);
    for (auto& c : n) c = (wchar_t)towlower(c);
    return h.find(n) != std::wstring::npos;
}

inline Accent AccentFor(const std::wstring& id, const std::wstring& name, DeviceKind kind) {
    Accent a;
    if (id.rfind(L"aula:", 0) == 0 || ContainsNoCase(name, L"aula")) {
        a.main = RGB(255, 200, 40);
        a.deep = RGB(18, 18, 18);
        a.onLight = RGB(168, 120, 0);
        a.solidTile = true;
        a.name = L"Amarillo AULA";
        return a;
    }
    switch (kind) {
        case DeviceKind::Mouse:
            a.main = RGB(108, 140, 255);
            a.deep = RGB(25, 38, 92);
            a.onLight = RGB(36, 58, 150);
            a.name = L"Azul medianoche";
            break;
        case DeviceKind::Gamepad:
            a.main = RGB(52, 199, 89);
            a.deep = RGB(14, 74, 36);
            a.onLight = RGB(20, 120, 52);
            a.name = L"Verde";
            break;
        case DeviceKind::Headset:
            a.main = RGB(176, 140, 255);
            a.deep = RGB(52, 30, 110);
            a.onLight = RGB(98, 60, 190);
            a.name = L"Violeta";
            break;
        case DeviceKind::Keyboard:
            a.main = RGB(45, 212, 191);
            a.deep = RGB(12, 74, 68);
            a.onLight = RGB(13, 128, 115);
            a.name = L"Turquesa";
            break;
        default:
            break;
    }
    return a;
}

}  // namespace bh
