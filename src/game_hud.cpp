#include "game_hud.h"
#include "config.h"

#include <cstdio>

GameHud g_GameHud;

namespace {

// The canvas's values. The page is written once at start-up, so everything
// that can change in a session is a bound value, not markup.
enum Number { kScale, kOffsetX, kOffsetY, kPillOpacity, kNumbers };
constexpr int kCorners = 4;                           // in Corner's order
constexpr int kCornerBit = 0;
constexpr int kPillBit = kCornerBit + kCorners;       // one per FpsLevel; none on = no box
constexpr int kTextBit = kPillBit + kLevelCount;      // one per text colour
constexpr int kSwitches = kTextBit + kTextColorCount;

constexpr float kBaseFontSize = 22.0f;                // A_Style_FZTextBlock_HudSmall's

// How long the HUD must be free of every mod's layer before ours goes up. Longer
// after another mod took the screen, since it may only have hidden its layer for
// a moment (a screenshot).
constexpr DWORD kClaimMs = 100;
constexpr DWORD kReclaimMs = 2000;
constexpr DWORD kProbeMs = 1000;

std::string Hex(COLORREF c) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#FF%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
    return buf;
}

std::string VisibleIf(int bit) {
    return " Visibility=\"{Binding B" + std::to_string(bit) +
           ", Converter={StaticResource A_FZBooleanToVisibilityConverter}}\"";
}

std::string Bind(Number n) {
    return "\"{Binding N" + std::to_string(n) + "}\"";
}

} // namespace

// Alignment and colours can't be bound in a canvas, so there's one badge per
// corner, each with one box per colour and one text per colour, and switches
// pick which of them show.
HudCanvasSpec BuildHudCanvas() {
    struct CornerPlace { const char *h, *v, *origin; };
    static const CornerPlace corners[kCorners] = {
        {"Left", "Top", "0,0"}, {"Right", "Top", "1,0"}, {"Right", "Bottom", "1,1"}, {"Left", "Bottom", "0,1"},
    };

    std::string x;
    for (int c = 0; c < kCorners; ++c) {
        x += std::string("<Grid HorizontalAlignment=\"") + corners[c].h + "\" VerticalAlignment=\"" + corners[c].v +
             "\" RenderTransformOrigin=\"" + corners[c].origin + "\"" + VisibleIf(kCornerBit + c) + ">\n";
        x += "<Grid.RenderTransform>\n<TransformGroup>\n";
        x += "<ScaleTransform ScaleX=" + Bind(kScale) + " ScaleY=" + Bind(kScale) + " />\n";
        x += "<TranslateTransform X=" + Bind(kOffsetX) + " Y=" + Bind(kOffsetY) + " />\n";
        x += "</TransformGroup>\n</Grid.RenderTransform>\n";

        x += "<Grid Opacity=" + Bind(kPillOpacity) + ">\n";
        for (int i = 0; i < kLevelCount; ++i) {
            x += "<local:FZMaterial Preset=\"{DynamicResource A_FZMaterialPresetRoundtangle_HudItem}\" Color=\"" +
                 Hex(kPillColors[i]) + "\"" + VisibleIf(kPillBit + i) + " />\n";
        }
        x += "</Grid>\n";

        for (int i = 0; i < kTextColorCount; ++i) {
            x += "<local:FZTextBlock Style=\"{StaticResource A_Style_FZTextBlock_HudSmall}\" Text=\"{Binding T0}\" Color=\"" +
                 Hex(kTextColors[i]) + "\" Margin=\"12,4,12,4\" VerticalAlignment=\"Center\"" + VisibleIf(kTextBit + i) + " />\n";
        }
        x += "</Grid>\n";
    }
    return {x, kNumbers, 1, kSwitches};
}

bool GameHud::Init(const FH2ModApi* api, FH2Mod* mod) {
    if (api->api_version < 2) return false;
    const auto* hud = static_cast<const FH2HudInterface*>(api->get_interface(FH2_HUD_INTERFACE, FH2_HUD_INTERFACE_VERSION));
    if (!hud || hud->size < sizeof(FH2HudInterface)) {
        api->log(mod, "this platform has no HUD canvas (it needs 2.9.3 or later)");
        return false;
    }

    FH2HudLayer layer{};
    layer.size = sizeof(layer);
    layer.parts = FH2_HUD_PART_CANVAS;
    if (!hud->add_hud_layer(mod, &layer)) return false;   // the platform logs why

    const HudCanvasSpec spec = BuildHudCanvas();
    FH2HudCanvas canvas{};
    canvas.size = sizeof(canvas);
    canvas.xaml = spec.xaml.c_str();
    canvas.numbers = spec.numbers;
    canvas.texts = spec.texts;
    canvas.switches = spec.switches;
    if (!hud->add_hud_canvas(mod, &canvas)) return false;

    m_mod = mod;
    m_hud = hud;
    return true;
}

bool GameHud::Usable() {
    if (!m_hud) return false;
    // While our layer is up it works. Otherwise ask now and then: a hide is refused
    // only when the layer is off for the session, and does nothing when it isn't up.
    const DWORD now = GetTickCount();
    if (now - m_lastProbe < kProbeMs) return true;
    m_lastProbe = now;
    if (m_hud->hud_status(m_mod) & (FH2_HUD_SHOWN | FH2_HUD_AVAILABLE)) return true;
    if (m_hud->show_hud_layer(m_mod, 0)) return true;     // still starting up
    m_hud = nullptr;
    return false;
}

bool GameHud::Update(bool visible) {
    if (!m_hud) return false;
    const uint32_t bits = m_hud->hud_status(m_mod);
    const bool onScreen = (bits & FH2_HUD_ON_SCREEN) != 0;

    if (bits & FH2_HUD_SHOWN) {
        m_wasClean = false;
        if (visible) SendBadge();
        else m_hud->show_hud_layer(m_mod, 0);
        return onScreen;
    }

    // One mod's layer is on screen at a time and the newest wins, so only go up
    // when nobody else's is: a counter shouldn't close another mod's editor.
    constexpr uint32_t kFree = FH2_HUD_AVAILABLE | FH2_HUD_ON_SCREEN | FH2_HUD_CLEAN;
    const DWORD now = GetTickCount();
    if (!visible || (bits & kFree) != kFree) {
        m_wasClean = false;
        return onScreen;
    }
    if (!m_wasClean) {
        m_wasClean = true;
        m_cleanSince = now;
    }
    if (now - m_cleanSince < ((bits & FH2_HUD_TAKEN) ? kReclaimMs : kClaimMs)) return onScreen;

    m_wasClean = false;
    SendBadge();
    m_hud->show_hud_layer(m_mod, FH2_HUD_PART_CANVAS);
    return onScreen;
}

// The platform passes on only what changed, so this can send everything.
void GameHud::SendBadge() {
    const Badge badge = MakeBadge();
    const int corner = static_cast<int>(g_Config.position);
    const bool right = g_Config.position == Corner::TopRight || g_Config.position == Corner::BottomRight;
    const bool bottom = g_Config.position == Corner::BottomRight || g_Config.position == Corner::BottomLeft;

    float n[kNumbers];
    n[kScale] = static_cast<float>(g_Config.fontSize) / kBaseFontSize;
    n[kOffsetX] = static_cast<float>(right ? -g_Config.marginX : g_Config.marginX);
    n[kOffsetY] = static_cast<float>(bottom ? -g_Config.marginY : g_Config.marginY);
    n[kPillOpacity] = static_cast<float>(g_Config.bgAlpha) / 255.0f;

    uint32_t on = 1u << (kCornerBit + corner);
    if (g_Config.showBackground) on |= 1u << (kPillBit + static_cast<int>(badge.level));
    on |= 1u << (kTextBit + badge.textColor);

    m_hud->set_hud_canvas_numbers(m_mod, n, kNumbers);
    m_hud->set_hud_canvas_text(m_mod, 0, badge.Text().c_str());
    m_hud->set_hud_canvas_switches(m_mod, on);
}
