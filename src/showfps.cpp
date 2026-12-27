#include "fh2mod.h"
#include "fh2mod_l10n.h"
#include "showfps_l10n.inc"
#include "config.h"
#include "fps_counter.h"
#include "gpu_monitor.h"
#include "game_hud.h"
#include "menu_hud.h"
#include "dxgi_hook.h"

#include <windows.h>
#include <cstdio>
#include <string>

namespace {

HINSTANCE g_hInst = nullptr;
const FH2ModApi* g_api = nullptr;
FH2Mod* g_mod = nullptr;
std::wstring g_modDir;

static std::wstring GetModuleDir() {
    wchar_t path[MAX_PATH] = {0};
    if (g_hInst && GetModuleFileNameW(g_hInst, path, MAX_PATH)) {
        wchar_t* lastSlash = wcsrchr(path, L'\\');
        if (lastSlash) {
            *lastSlash = L'\0';
            return std::wstring(path);
        }
    }
    if (g_api && g_api->azimuth_dir) {
        return std::wstring(g_api->azimuth_dir) + L"\\fh2-mods";
    }
    return L"fh2-mods";
}

void OnSettingChange_Enabled(void* user, const char* key, int value) {
    (void)user; (void)key;
    g_Config.enabled = (value != 0);
    SaveConfig(g_modDir);
}

void OnSettingChange_GpuUsage(void* user, const char* key, int value) {
    (void)user; (void)key;
    g_Config.showGpuUsage = (value != 0);
    SaveConfig(g_modDir);
}

void OnSettingChange_FrameTime(void* user, const char* key, int value) {
    (void)user; (void)key;
    g_Config.showFrameTime = (value != 0);
    SaveConfig(g_modDir);
}

void OnSettingChange_Background(void* user, const char* key, int value) {
    (void)user; (void)key;
    g_Config.showBackground = (value != 0);
    SaveConfig(g_modDir);
}

void OnSettingChange_Position(void* user, const char* key, int value) {
    (void)user; (void)key;
    g_Config.position = (value != 0) ? Corner::TopRight : Corner::TopLeft;
    SaveConfig(g_modDir);
}

void OnSettingChange_Detailed(void* user, const char* key, int value) {
    (void)user; (void)key;
    g_Config.detailed = (value != 0);
    SaveConfig(g_modDir);
}

void OnSettingChange_DynamicColor(void* user, const char* key, int value) {
    (void)user; (void)key;
    g_Config.dynamicColor = (value != 0);
    SaveConfig(g_modDir);
}

void OnSettingSlide_FontSize(void* user, const char* key, float value) {
    (void)user; (void)key;
    int sz = static_cast<int>(value + 0.5f);
    if (sz < 10) sz = 10;
    if (sz > 48) sz = 48;
    g_Config.fontSize = sz;
    SaveConfig(g_modDir);
}

void OnSettingSlide_TextColor(void* user, const char* key, float value) {
    (void)user; (void)key;
    int p = static_cast<int>(value + 0.5f);
    if (p < 0) p = 0;
    if (p > 5) p = 5;
    g_Config.textColorPreset = static_cast<TextColorPreset>(p);
    SaveConfig(g_modDir);
}

// Handles the hotkey and keeps the counter up to date: in the driving HUD while
// that's on screen, and in the menus otherwise.
DWORD WINAPI DisplayThread(LPVOID) {
    bool wasHotkeyDown = false;
    bool hudUsable = true;
    for (;;) {
        if (g_Config.toggleHotkey > 0) {
            const bool isDown = (GetAsyncKeyState(g_Config.toggleHotkey) & 0x8000) != 0;
            if (isDown && !wasHotkeyDown) g_Config.enabled = !g_Config.enabled;
            wasHotkeyDown = isDown;
        }

        if (hudUsable && !g_GameHud.Usable()) {
            hudUsable = false;
            g_api->log(g_mod, "the driving HUD can't show the counter this session (see [HUD layer] in this log)");
        }

        const bool driving = g_GameHud.Update(g_Config.enabled);
        g_MenuHud.Update(g_Config.enabled, !driving);
        Sleep(33);
    }
    return 0;
}

DWORD WINAPI WorkerThread(LPVOID) {
    // 1. Initialize FPS counter
    g_FpsCounter.Init();

    // 2. Initialize GPU utilization monitor
    g_GpuMonitor.Start();

    // 3. Start drawing the counter
    if (HANDLE display = CreateThread(nullptr, 0, DisplayThread, nullptr, 0, nullptr)) {
        CloseHandle(display);
    } else {
        g_api->log(g_mod, "Failed to start the display thread");
    }

    // 4. Hook DXGI SwapChain Present for exact frame timing
    if (!InstallDxgiHooks(g_api, g_mod)) {
        g_api->log(g_mod, "Failed to install DXGI hooks (fallback timer active)");
    }

    // 5. Bugtrap: watch for the frame counter stalling (FPS stuck at 0) and log why
    const DWORD kReportAfterMs = 3000;
    const DWORD kRetryAfterMs = 10000;
    uint64_t lastFrames = g_FpsCounter.GetTotalFrames();
    DWORD stallStart = GetTickCount();
    bool reported = false, retried = false;
    for (;;) {
        Sleep(1000);
        DxgiHookService(g_api, g_mod);
        const uint64_t frames = g_FpsCounter.GetTotalFrames();
        const DWORD now = GetTickCount();
        char msg[256];

        // No game yet: Azimuth's launcher is up, and nothing presents through dxgi until Play is
        // pressed. Counting that as a stall added the vtable hooks before the game's first frame,
        // which then looped with the Steam overlay's hooks (a stack overflow as the game started,
        // launched from Steam, whenever Play was pressed more than 10 s after the launcher opened).
        if (!g_api->game_base()) {
            stallStart = now;
            continue;
        }

        if (frames != lastFrames) {
            if (reported) {
                std::snprintf(msg, sizeof(msg), "[bugtrap] frames resumed after %lu ms stall (total frames %llu)",
                              static_cast<unsigned long>(now - stallStart), static_cast<unsigned long long>(frames));
                g_api->log(g_mod, msg);
            }
            lastFrames = frames;
            stallStart = now;
            reported = retried = false;
            continue;
        }

        const DWORD stalledMs = now - stallStart;
        if (!reported && stalledMs >= kReportAfterMs) {
            reported = true;
            HWND fg = GetForegroundWindow();
            std::snprintf(msg, sizeof(msg),
                "[bugtrap] no frames for %lu ms: totalFrames=%llu sinceLast=%.2fs fps=%.1f interval=%dms "
                "foreground=%p minimized=%d",
                static_cast<unsigned long>(stalledMs), static_cast<unsigned long long>(frames),
                g_FpsCounter.SecondsSinceLastFrame(), g_FpsCounter.GetFps(), g_Config.updateIntervalMs,
                static_cast<void*>(fg), fg && IsIconic(fg) ? 1 : 0);
            g_api->log(g_mod, msg);
            DxgiHookDiagnose(g_api, g_mod, false);
        }
        if (!retried && stalledMs >= kRetryAfterMs) {
            retried = true;
            g_api->log(g_mod, "[bugtrap] still no frames, retrying hooks");
            DxgiHookDiagnose(g_api, g_mod, true);
        }
    }
    return 0;
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
    (void)lpvReserved;
    if (fdwReason == DLL_PROCESS_ATTACH) {
        g_hInst = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
    }
    return TRUE;
}

FH2MOD_EXPORT int fh2mod_init(const FH2ModApi* api) {
    if (!api || api->api_version < 1) return 1;

    g_api = api;
    g_modDir = GetModuleDir();

    FH2ModInfo info{};
    info.size             = sizeof(info);
    info.name             = "ShowFPS";
    info.version          = SHOWFPS_VERSION;
    info.github_repo      = "qiangqiang101/ShowFPS";
    info.platform_version = FH2MOD_PLATFORM_VERSION;
    info.description      = FH2_TR_DESCRIPTION("Shows an FPS counter and GPU usage in the game.");
    info.check_updates    = 0;

    g_mod = api->register_mod(&info);
    if (!g_mod) return 1;
    FH2_ADD_TRANSLATIONS(api, g_mod, showfps_translations);

    api->log(g_mod, "ShowFPS " SHOWFPS_VERSION " starting...");

    // Load settings from ShowFPS.ini located next to ShowFPS.dll
    LoadConfig(g_modDir);

    // Both change the game's UI files, which are written once every mod's
    // fh2mod_init has returned
    if (g_GameHud.Init(api, g_mod)) api->log(g_mod, "counter added to the driving HUD");
    if (g_MenuHud.Init(api, g_mod)) api->log(g_mod, "counter added to the menus");

    // Register settings in Pause > Settings > MODS if supported
    if (api->api_version >= 4) {
        FH2Setting sEnabled{};
        sEnabled.size        = sizeof(sEnabled);
        sEnabled.key         = "ShowFPS_Enabled";
        sEnabled.label       = FH2_TR(api, g_mod, "row.Enabled.label", "Show FPS Counter");
        sEnabled.description = FH2_TR(api, g_mod, "row.Enabled.description", "Shows the frame rate in real time. F11 turns it on and off too.");
        sEnabled.value       = g_Config.enabled ? 1 : 0;
        sEnabled.on_change   = OnSettingChange_Enabled;
        api->add_setting(g_mod, &sEnabled);

        FH2Setting sGpu{};
        sGpu.size        = sizeof(sGpu);
        sGpu.key         = "ShowFPS_GPU";
        sGpu.label       = FH2_TR(api, g_mod, "row.GPU.label", "Show GPU Usage (%)");
        sGpu.description = FH2_TR(api, g_mod, "row.GPU.description", "Shows the GPU load next to the FPS, e.g. 60 GPU: 84%.");
        sGpu.value       = g_Config.showGpuUsage ? 1 : 0;
        sGpu.on_change   = OnSettingChange_GpuUsage;
        api->add_setting(g_mod, &sGpu);

        FH2Setting sFrameTime{};
        sFrameTime.size        = sizeof(sFrameTime);
        sFrameTime.key         = "ShowFPS_FrameTime";
        sFrameTime.label       = FH2_TR(api, g_mod, "row.FrameTime.label", "Show Frame Time (ms)");
        sFrameTime.description = FH2_TR(api, g_mod, "row.FrameTime.description", "Shows the time per frame, in milliseconds, next to the FPS.");
        sFrameTime.value       = g_Config.showFrameTime ? 1 : 0;
        sFrameTime.on_change   = OnSettingChange_FrameTime;
        api->add_setting(g_mod, &sFrameTime);

        FH2Setting sBg{};
        sBg.size        = sizeof(sBg);
        sBg.key         = "ShowFPS_Background";
        sBg.label       = FH2_TR(api, g_mod, "row.Background.label", "Show Background Box");
        sBg.description = FH2_TR(api, g_mod, "row.Background.description", "On: the counter has a colored box behind it. Off: text only.");
        sBg.value       = g_Config.showBackground ? 1 : 0;
        sBg.on_change   = OnSettingChange_Background;
        api->add_setting(g_mod, &sBg);

        FH2Setting sPos{};
        sPos.size        = sizeof(sPos);
        sPos.key         = "ShowFPS_Position";
        sPos.label       = FH2_TR(api, g_mod, "row.Position.label", "Corner: Top-Right");
        sPos.description = FH2_TR(api, g_mod, "row.Position.description", "On: the counter is in the top-right corner. Off: top-left.");
        sPos.value       = (g_Config.position == Corner::TopRight) ? 1 : 0;
        sPos.on_change   = OnSettingChange_Position;
        api->add_setting(g_mod, &sPos);

        FH2Setting sDynColor{};
        sDynColor.size        = sizeof(sDynColor);
        sDynColor.key         = "ShowFPS_DynamicColor";
        sDynColor.label       = FH2_TR(api, g_mod, "row.DynamicColor.label", "Dynamic Color by FPS");
        sDynColor.description = FH2_TR(api, g_mod, "row.DynamicColor.description", "Colors the text by frame rate: green from 50, yellow from 30, red below 30.");
        sDynColor.value       = g_Config.dynamicColor ? 1 : 0;
        sDynColor.on_change   = OnSettingChange_DynamicColor;
        api->add_setting(g_mod, &sDynColor);

        FH2Setting sDetailed{};
        sDetailed.size        = sizeof(sDetailed);
        sDetailed.key         = "ShowFPS_Detailed";
        sDetailed.label       = FH2_TR(api, g_mod, "row.Detailed.label", "Detailed Decimal FPS");
        sDetailed.description = FH2_TR(api, g_mod, "row.Detailed.description", "Shows one decimal, e.g. 59.8, instead of whole numbers.");
        sDetailed.value       = g_Config.detailed ? 1 : 0;
        sDetailed.on_change   = OnSettingChange_Detailed;
        api->add_setting(g_mod, &sDetailed);

        // Sliders (API 5+)
        if (api->api_version >= 5) {
            FH2Setting sFontSize{};
            sFontSize.size         = sizeof(sFontSize);
            sFontSize.key          = "ShowFPS_FontSize";
            // L10N(slider-label): a slider
            sFontSize.label        = FH2_TR(api, g_mod, "row.FontSize.label", "Font Size");
            sFontSize.description  = FH2_TR(api, g_mod, "row.FontSize.description", "The size of the counter's text, 12 to 32.");
            sFontSize.kind         = FH2_SETTING_SLIDER;
            sFontSize.min          = static_cast<float>(kMinFontSize);
            sFontSize.max          = static_cast<float>(kMaxFontSize);
            sFontSize.step         = 1.0f;
            sFontSize.slider_value = static_cast<float>(g_Config.fontSize);
            sFontSize.decimals     = 0;
            sFontSize.on_slide     = OnSettingSlide_FontSize;
            api->add_setting(g_mod, &sFontSize);

            FH2Setting sColor{};
            sColor.size         = sizeof(sColor);
            sColor.key          = "ShowFPS_TextColor";
            // L10N(slider-label): a slider
            sColor.label        = FH2_TR(api, g_mod, "row.TextColor.label", "Text Color (0-4)");
            sColor.description  = FH2_TR(api, g_mod, "row.TextColor.description", "0 = white, 1 = green, 2 = yellow, 3 = cyan, 4 = red. Dynamic Color by FPS overrides it.");
            sColor.kind         = FH2_SETTING_SLIDER;
            sColor.min          = 0.0f;
            sColor.max          = 4.0f;
            sColor.step         = 1.0f;
            sColor.slider_value = static_cast<float>(static_cast<int>(g_Config.textColorPreset));
            sColor.decimals     = 0;
            sColor.on_slide     = OnSettingSlide_TextColor;
            api->add_setting(g_mod, &sColor);
        }
    }

    // Launch background worker thread for DXGI hooking, GPU monitoring and drawing
    HANDLE thread = CreateThread(nullptr, 0, WorkerThread, nullptr, 0, nullptr);
    if (thread) {
        CloseHandle(thread);
    }

    api->log(g_mod, "ShowFPS initialized");
    return 0;
}
