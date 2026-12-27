#include "menu_hud.h"
#include "config.h"

#include <algorithm>
#include <cstdio>
#include <mutex>

MenuHud g_MenuHud;

namespace {

// Page texts can only be text, so what's a switch in the driving HUD is a text here
// too: "1" shows its element and "" hides it.
constexpr int kCorners = 4;
constexpr int kCornerText = 0;                            // in Corner's order
constexpr int kPillText = kCornerText + kCorners;         // one per FpsLevel
constexpr int kColorText = kPillText + kLevelCount;       // one per text color
constexpr int kSizeText = kColorText + kTextColorCount;   // the font size
constexpr int kPartText = kSizeText + 1;                  // the counter's text, in parts
constexpr int kTexts = kPartText + kBadgeParts;

std::mutex g_mutex;
std::string g_texts[kTexts];

std::string TextName(int i) { return "ShowFPS_" + std::to_string(i); }

void GetText(void* user, void*, char* out, size_t size) {
    std::lock_guard<std::mutex> lock(g_mutex);
    std::snprintf(out, size, "%s", g_texts[reinterpret_cast<intptr_t>(user)].c_str());
}

std::string Color(COLORREF c, int alpha = 255) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X%02X", alpha, GetRValue(c), GetGValue(c), GetBValue(c));
    return buf;
}

const char kFromPage[] = "RelativeSource={RelativeSource FindAncestor, AncestorType=Page}";

std::string VisibleIf(int text) {
    return " Visibility=\"{Binding FH2Mod_Text_" + TextName(text) + ", Converter={StaticResource A_StringVisConverter}, " +
           kFromPage + ", FallbackValue=Collapsed}\"";
}

// The size can't be bound to a text, so a trigger for each size the slider has scales
// the counter from the size it's written with.
const char kSizeStyle[] = "ShowFPS_Style_Size";

std::string SizeStyleXaml() {
    std::string x = std::string("<Style x:Key=\"") + kSizeStyle + "\" TargetType=\"Grid\">\r\n<Style.Triggers>\r\n";
    for (int size = kMinFontSize; size <= kMaxFontSize; ++size) {
        if (size == g_Config.fontSize) continue;
        char scale[16];
        std::snprintf(scale, sizeof(scale), "%.4f", static_cast<double>(size) / g_Config.fontSize);
        x += "<DataTrigger Binding=\"{Binding FH2Mod_Text_" + TextName(kSizeText) + ", " + kFromPage + "}\" Value=\"" +
             std::to_string(size) + "\">\r\n<Setter Property=\"RenderTransform\">\r\n<Setter.Value>\r\n<ScaleTransform ScaleX=\"" +
             scale + "\" ScaleY=\"" + scale + "\" />\r\n</Setter.Value>\r\n</Setter>\r\n</DataTrigger>\r\n";
    }
    return x + "</Style.Triggers>\r\n</Style>\r\n";
}

// This file loads before the HUD's own styles, so it can only use the Global_ ones.
std::string CounterXaml() {
    struct CornerPlace { const char *h, *v, *origin; bool right, bottom; };
    static const CornerPlace places[kCorners] = {
        {"Left", "Top", "0,0", false, false},    {"Right", "Top", "1,0", true, false},
        {"Right", "Bottom", "1,1", true, true}, {"Left", "Bottom", "0,1", false, true},
    };
    const int size = g_Config.fontSize;
    const std::string pad = std::to_string(MulDiv(12, size, 22)) + "," + std::to_string(MulDiv(4, size, 22));
    const std::string mx = std::to_string(g_Config.marginX), my = std::to_string(g_Config.marginY);

    std::string x;
    for (int c = 0; c < kCorners; ++c) {
        const CornerPlace& p = places[c];
        x += std::string("<Grid HorizontalAlignment=\"") + p.h + "\" VerticalAlignment=\"" + p.v + "\" Margin=\"" +
             (p.right ? "0" : mx) + "," + (p.bottom ? "0" : my) + "," + (p.right ? mx : "0") + "," + (p.bottom ? my : "0") +
             "\" RenderTransformOrigin=\"" + p.origin + "\" Style=\"{StaticResource " + kSizeStyle + "}\"" +
             VisibleIf(kCornerText + c) + ">\r\n";
        for (int i = 0; i < kLevelCount; ++i) {
            x += "<local:FZMaterial Preset=\"{StaticResource A_FZMaterialPresetRoundtangle_HudItem}\" Color=\"" +
                 Color(kPillColors[i], g_Config.bgAlpha) + "\"" + VisibleIf(kPillText + i) + " />\r\n";
        }
        for (int i = 0; i < kTextColorCount; ++i) {
            x += "<StackPanel Orientation=\"Horizontal\" Margin=\"" + pad + "," + pad + "\"" + VisibleIf(kColorText + i) + ">\r\n";
            for (int t = 0; t < kBadgeParts; ++t) {
                x += "<local:FZTextBlock Style=\"{StaticResource A_Style_FZTextBlock_AnthemB}\" FontSize=\"" + std::to_string(size) +
                     "\" Color=\"" + Color(kTextColors[i]) + "\" Text=\"{Binding FH2Mod_Text_" + TextName(kPartText + t) + ", " +
                     kFromPage + "}\" />\r\n";
            }
            x += "</StackPanel>\r\n";
        }
        x += "</Grid>\r\n";
    }
    return x;
}

} // namespace

bool AddCounterToBars(std::string& xaml) {
    std::string out = xaml;
    const std::string counter = CounterXaml();
    // The top bar with and without tokens, and the help bar of the walk-in garage's two
    // pages, which have no top bar. Each fills the page, and no page has two of them.
    struct Bar { const char *key, *content; };
    static const Bar bars[] = {
        {"A_ControlTemplate_PlayerBar", "<local:PlayerBarControl"},
        {"A_ControlTemplate_PlayerBar_WithTokens", "<local:PlayerBarControl"},
        {"A_ControlTemplate_E3ButtonBar", "<ContentPresenter"},
    };
    for (const Bar& b : bars) {
        const std::string key = std::string("<ControlTemplate x:Key=\"") + b.key + "\"";
        const size_t start = out.find(key);
        if (start == std::string::npos || out.find(key, start + 1) != std::string::npos) return false;
        const size_t end = out.find("</ControlTemplate>", start);
        const size_t bar = out.find(b.content, start);
        if (end == std::string::npos || bar == std::string::npos || bar > end) return false;
        const size_t grid = out.rfind("</Grid>", end);   // the template's root
        if (grid == std::string::npos || grid < bar) return false;
        out.insert(grid, counter);
    }
    out.insert(out.find("<ControlTemplate "), SizeStyleXaml());   // before what uses it
    xaml = out;
    return true;
}

bool MenuHud::Init(const FH2ModApi* api, FH2Mod* mod) {
    if (api->api_version < 14) {
        api->log(mod, "no counter in the menus: it needs platform 2.10.0 or later");
        return false;
    }
    static const char kFile[] = "Resources/Anthem/Shared_Bars.xaml";
    std::string xaml(api->read_game_file(mod, "UI.zip", kFile, nullptr, 0), '\0');
    if (xaml.empty() || api->read_game_file(mod, "UI.zip", kFile, xaml.data(), xaml.size()) != xaml.size() || !AddCounterToBars(xaml)) {
        api->log(mod, "no counter in the menus: the game's Shared_Bars.xaml isn't as expected");
        return false;
    }
    for (int i = 0; i < kTexts; ++i) {
        if (!api->add_page_text(mod, TextName(i).c_str(), GetText, reinterpret_cast<void*>(static_cast<intptr_t>(i)))) return false;
    }
    if (!api->set_file(mod, (std::string("UI/") + kFile).c_str(), xaml.data(), xaml.size())) {
        api->log(mod, "no counter in the menus: Shared_Bars.xaml couldn't be replaced (see the line above)");
        return false;
    }
    m_mod = mod;
    m_api = api;
    return true;
}

void MenuHud::Update(bool visible, bool menusUp) {
    if (!m_api || !menusUp) return;

    // Settings and the hotkey show at once; the numbers at the player's own pace
    const DWORD now = GetTickCount();
    const bool numbers = now - m_lastText >= static_cast<DWORD>(g_Config.updateIntervalMs);
    if (numbers) m_lastText = now;

    const Badge badge = MakeBadge();
    std::string texts[kTexts];
    if (visible) texts[kCornerText + static_cast<int>(g_Config.position)] = "1";
    if (g_Config.showBackground) texts[kPillText + static_cast<int>(badge.level)] = "1";
    texts[kColorText + badge.textColor] = "1";
    texts[kSizeText] = std::to_string(g_Config.fontSize);
    for (int t = 0; t < kBadgeParts; ++t) texts[kPartText + t] = badge.parts[t];

    for (int i = 0; i < (numbers ? kTexts : kPartText); ++i) {
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            if (g_texts[i] == texts[i]) continue;
            g_texts[i] = texts[i];
        }
        m_api->page_text_changed(m_mod, TextName(i).c_str(), nullptr);
    }
}
