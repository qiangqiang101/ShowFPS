#include "badge.h"
#include "config.h"
#include "fps_counter.h"
#include "gpu_monitor.h"

#include <algorithm>
#include <cstdio>
#include <dwmapi.h>

const COLORREF kTextColors[kTextColorCount] = {
    RGB(255, 255, 255), // White
    RGB(74, 222, 128),  // Green
    RGB(250, 204, 21),  // Yellow/Amber
    RGB(56, 189, 248),  // Cyan
    RGB(248, 113, 113), // Red
};

const COLORREF kPillColors[kLevelCount] = {
    RGB(30, 142, 118), // Teal Green
    RGB(202, 138, 4),  // Amber
    RGB(220, 38, 38),  // Red
};

namespace {

// The display's refresh rate, for when the Present hooks get no calls at all
float RefreshRateFallback() {
    static const DWORD s_start = GetTickCount();
    if (GetTickCount() - s_start <= 3000) return 0.0f;
    DWM_TIMING_INFO ti{};
    ti.cbSize = sizeof(ti);
    // Windows 8.1 and later only take a null window here
    if (FAILED(DwmGetCompositionTimingInfo(nullptr, &ti)) || ti.rateRefresh.uiDenominator == 0) return 0.0f;
    return static_cast<float>(ti.rateRefresh.uiNumerator) / static_cast<float>(ti.rateRefresh.uiDenominator);
}

} // namespace

std::string Badge::Text() const {
    std::string s;
    for (const std::string& p : parts) s += p;
    return s;
}

Badge MakeBadge() {
    float fps = g_FpsCounter.GetFps();
    float ft = g_FpsCounter.GetFrameTimeMs();
    if (g_FpsCounter.GetTotalFrames() == 0) {
        const float refresh = RefreshRateFallback();
        if (refresh > 0.0f) {
            fps = refresh;
            ft = 1000.0f / refresh;
        }
    }

    Badge b;
    char buf[32];
    // Capped at 250, to keep the values few: see kBadgeParts
    const auto split = [&buf](float v, bool tenths, std::string& whole, std::string& tenth) {
        std::snprintf(buf, sizeof(buf), tenths ? "%.1f" : "%.0f", std::clamp(v, 0.0f, 250.0f));
        whole = buf;
        const size_t dot = whole.find('.');
        if (dot == std::string::npos) return;
        tenth = whole.substr(dot);
        whole.resize(dot);
    };
    split(fps, g_Config.detailed, b.parts[0], b.parts[1]);
    if (g_Config.showGpuUsage) {
        std::snprintf(buf, sizeof(buf), " GPU: %d%%", std::clamp(g_GpuMonitor.GetGpuUsage(), 0, 100));
        b.parts[2] = buf;
    } else {
        b.parts[2] = " FPS";
    }
    if (g_Config.showFrameTime) {
        split(ft, true, b.parts[3], b.parts[4]);
        b.parts[3] = " " + b.parts[3];
        b.parts[4] += " ms";
    }

    b.level = fps >= 50.0f ? FpsLevel::Good : fps >= 30.0f ? FpsLevel::Fair : FpsLevel::Poor;

    if (g_Config.dynamicColor || g_Config.textColorPreset == TextColorPreset::Dynamic) {
        b.textColor = b.level == FpsLevel::Good ? 1 : b.level == FpsLevel::Fair ? 2 : 4;
    } else {
        b.textColor = static_cast<int>(g_Config.textColorPreset);
    }
    return b;
}
