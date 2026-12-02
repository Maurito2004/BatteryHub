// Hover card: appears when the mouse rests on a device (taskbar strip or tray
// icon) and shows its name, connection, level, an estimate of the time left and
// a 24-hour chart with the forecast. Layered, click-through, never activated.
#pragma once
#include <windows.h>

#include <string>
#include <vector>

#include "../core/history.h"
#include "palette.h"

namespace bh {

struct FlyoutData {
    std::wstring key;       // device id (or "__none__")
    std::wstring title;     // display name
    std::wstring subtitle;  // "Bluetooth", "Receptor 2.4 GHz"...
    DeviceKind kind = DeviceKind::Unknown;
    int percent = -1;
    bool charging = false, full = false, stale = false, low = false;
    bool simple = false;    // header only (no devices placeholder)
    bool noBattery = false; // connected, but the device never reports its level
    int lowThreshold = 15;
    std::vector<HistPoint> hist;
    Estimate est;
    Accent accent;
    bool light = false;     // light theme card
};

class Flyout {
public:
    // anchor: screen rect of the hovered item. Re-showing with another key moves
    // the card without fading; the same key just redraws it in place.
    void Show(HINSTANCE inst, const FlyoutData& data, const RECT& anchor, int dpi);
    void Hide();
    bool Visible() const { return hwnd_ && (visible_ || fadingOut_); }
    const std::wstring& Key() const { return key_; }
    void Destroy();

private:
    static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
    void Present(int alpha, int dy);
    void Tick();

    HWND hwnd_ = nullptr;
    HBITMAP dib_ = nullptr;
    int w_ = 0, h_ = 0, x_ = 0, y_ = 0, slide_ = 0;
    bool visible_ = false, fadingOut_ = false, above_ = true;
    unsigned long long fadeStart_ = 0;
    std::wstring key_;
};

bool RenderFlyoutPreviewPng(const wchar_t* path);  // dev aid: --preview-card <file.png>

}  // namespace bh
