#pragma once

#include <windows.h>
#include <string>

// What the counter shows now, the same in the driving HUD and in the menus.

enum class FpsLevel { Good, Fair, Poor };   // >= 50, 30-49, < 30

// The text's parts: "60", ".1", " GPU: 84%", " 16", ".6 ms". In the menus the
// platform shows at most 256 different texts for one name in a session, so each
// part must have fewer values than that.
constexpr int kBadgeParts = 5;

struct Badge {
    std::string parts[kBadgeParts];
    std::string Text() const;
    FpsLevel level = FpsLevel::Good;
    int textColor = 0;                      // 0=White, 1=Green, 2=Yellow, 3=Cyan, 4=Red
};

constexpr int kTextColorCount = 5;
extern const COLORREF kTextColors[kTextColorCount];
constexpr int kLevelCount = 3;
extern const COLORREF kPillColors[kLevelCount];   // by FpsLevel

Badge MakeBadge();
