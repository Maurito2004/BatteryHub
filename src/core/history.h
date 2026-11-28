// Battery history per device (last 7 days), used by the hover card: the
// 24-hour chart and the "time until empty" estimate. Stored locally only, as one
// REG_BINARY value per device under HKCU\Software\BatteryHub\History.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace bh {

struct BatteryReading;

#pragma pack(push, 1)
struct HistPoint {
    uint32_t t;        // Unix time, seconds
    uint8_t pct;       // 0..100
    uint8_t charging;  // 1 = on power (charging or full)
};
#pragma pack(pop)

uint32_t UnixNow();

// Live reading with a percentage: appends a point when the value or the charge
// state changes, or every 30 minutes as a heartbeat (keeps "connected time" known).
void HistoryRecord(const BatteryReading& r);

const std::vector<HistPoint>& HistoryGet(const std::wstring& id);

struct Estimate {
    bool ok = false;
    double hoursLeft = 0;  // until 0 %
};

// Fits the current discharge stretch (since the last charge), counting only time
// the device was actually connected, so days in a drawer don't skew the rate.
Estimate EstimateRemaining(const std::vector<HistPoint>& hist, int pctNow, bool charging);

// "~1 d 8 h", "~5 h 20 min", "~40 min"
std::wstring FormatDuration(double hours);

}  // namespace bh
