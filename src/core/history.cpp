#include "history.h"

#include <windows.h>

#include <cmath>
#include <map>

#include "device.h"

namespace bh {

namespace {

const wchar_t kHistKey[] = L"Software\\BatteryHub\\History";
constexpr uint32_t kKeepSec = 7u * 24 * 3600;
constexpr uint32_t kHeartbeatSec = 30u * 60;
constexpr uint32_t kMaxGapSec = 3u * 3600;  // longer gaps = device was away, not draining

std::map<std::wstring, std::vector<HistPoint>> g_cache;

std::vector<HistPoint>& Load(const std::wstring& id) {
    auto it = g_cache.find(id);
    if (it != g_cache.end()) return it->second;
    std::vector<HistPoint>& v = g_cache[id];
    DWORD size = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kHistKey, id.c_str(), RRF_RT_REG_BINARY, nullptr, nullptr, &size) ==
            ERROR_SUCCESS &&
        size >= sizeof(HistPoint)) {
        v.resize(size / sizeof(HistPoint));
        DWORD got = (DWORD)(v.size() * sizeof(HistPoint));
        if (RegGetValueW(HKEY_CURRENT_USER, kHistKey, id.c_str(), RRF_RT_REG_BINARY, nullptr, v.data(), &got) !=
            ERROR_SUCCESS)
            v.clear();
        // Drop anything malformed (future timestamps, bad values).
        uint32_t now = UnixNow();
        std::vector<HistPoint> ok;
        for (const auto& p : v)
            if (p.pct <= 100 && p.t <= now + 600 && (ok.empty() || p.t >= ok.back().t)) ok.push_back(p);
        v.swap(ok);
    }
    return v;
}

}  // namespace

uint32_t UnixNow() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER u;
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (uint32_t)((u.QuadPart - 116444736000000000ULL) / 10000000ULL);
}

void HistoryRecord(const BatteryReading& r) {
    if (r.percent < 0 || r.percent > 100 || !r.online) return;
    const int level = r.precise >= 0 && r.precise <= 100 ? r.precise : r.percent;
    if (r.id.rfind(L"xinput:", 0) == 0) return;  // slots, not devices (see SaveLastKnown)
    auto& v = Load(r.id);
    const uint32_t now = UnixNow();
    const uint8_t chg = (r.charge == Charge::Charging || r.charge == Charge::Full) ? 1 : 0;
    if (!v.empty()) {
        const HistPoint& last = v.back();
        if (now < last.t) return;  // clock went backwards; wait it out
        if (last.pct == level && last.charging == chg && now - last.t < kHeartbeatSec) return;
    }
    v.push_back({now, (uint8_t)level, chg});
    size_t drop = 0;
    while (drop < v.size() && now - v[drop].t > kKeepSec) ++drop;
    if (drop) v.erase(v.begin(), v.begin() + drop);
    RegSetKeyValueW(HKEY_CURRENT_USER, kHistKey, r.id.c_str(), REG_BINARY, v.data(),
                    (DWORD)(v.size() * sizeof(HistPoint)));
}

const std::vector<HistPoint>& HistoryGet(const std::wstring& id) { return Load(id); }

Estimate EstimateRemaining(const std::vector<HistPoint>& h, int pctNow, bool charging) {
    Estimate e;
    if (charging || pctNow <= 0 || h.size() < 2) return e;
    // Current discharge stretch: walk back until a charge (flag, or the level going up).
    size_t start = h.size() - 1;
    while (start > 0) {
        const HistPoint& prev = h[start - 1];
        const HistPoint& cur = h[start];
        // Voltage-based levels bounce a point or two; only a real charge restarts the stretch.
        if (prev.charging || cur.charging || cur.pct >= prev.pct + 5) break;
        --start;
    }
    if (h.back().charging) return e;
    // x = hours of connected time since the stretch began, y = percent.
    std::vector<double> xs, ys;
    double x = 0;
    for (size_t i = start; i < h.size(); ++i) {
        if (i > start) {
            uint32_t dt = h[i].t - h[i - 1].t;
            x += (dt <= kMaxGapSec ? dt : 0) / 3600.0;
        }
        xs.push_back(x);
        ys.push_back(h[i].pct);
    }
    const double span = xs.back();
    const double drop = ys.front() - ys.back();
    if (span < 1.0 || drop < 1.0) return e;  // not enough evidence yet
    double n = (double)xs.size(), sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (size_t i = 0; i < xs.size(); ++i) {
        sx += xs[i];
        sy += ys[i];
        sxx += xs[i] * xs[i];
        sxy += xs[i] * ys[i];
    }
    double den = n * sxx - sx * sx;
    double slope = den > 1e-9 ? (n * sxy - sx * sy) / den : -drop / span;
    // Step-wise devices (few levels) fit poorly; never trust a flatter line than the
    // plain average, nor a steeper one than 4x it.
    double avg = -drop / span;
    if (slope > avg * 0.25) slope = avg * 0.25;
    if (slope < avg * 4) slope = avg * 4;
    if (slope >= -0.01) return e;  // < 1 % per 100 h: too slow to say anything useful
    e.hoursLeft = pctNow / -slope;
    if (e.hoursLeft > 365.0 * 24) e.hoursLeft = 365.0 * 24;
    e.ok = true;
    return e;
}

std::wstring FormatDuration(double hours) {
    long mins = (long)std::lround(hours * 60);
    if (mins < 60) return Fmt(L"~%ld min", mins < 1 ? 1 : mins);
    if (mins < 48 * 60) {
        long h = mins / 60, m = (mins % 60) / 10 * 10;
        return m ? Fmt(L"~%ld h %ld min", h, m) : Fmt(L"~%ld h", h);
    }
    long h = mins / 60;
    long d = h / 24;
    h %= 24;
    return h ? Fmt(L"~%ld d %ld h", d, h) : Fmt(L"~%ld d", d);
}

}  // namespace bh
