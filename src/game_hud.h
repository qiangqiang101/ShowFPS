#pragma once

#include "fh2mod.h"
#include "fh2mod_hud.h"
#include "badge.h"

#include <windows.h>
#include <string>

// Draws the counter with the game's own UI, inside its free-roam HUD page,
// through the platform's HUD layer (a canvas; platform 2.9.3 and later).
class GameHud {
public:
    // From fh2mod_init only. False: this platform can't do it.
    bool Init(const FH2ModApi* api, FH2Mod* mod);

    // False once the platform has left the layer out or switched it off.
    bool Usable();

    // A few times a second or more, from one thread: shows, updates or hides
    // the counter, and keeps the layer's lease. Returns whether the driving HUD page
    // is on screen: in the menus and the garage it isn't, so nothing of ours is seen.
    bool Update(bool visible);

private:
    void SendBadge();

    const FH2HudInterface* m_hud = nullptr;
    FH2Mod* m_mod = nullptr;
    bool m_wasClean = false;
    DWORD m_cleanSince = 0;
    DWORD m_lastProbe = 0;
};

extern GameHud g_GameHud;

// The canvas's XAML and how many values it binds
struct HudCanvasSpec {
    std::string xaml;
    uint32_t numbers, texts, switches;
};
HudCanvasSpec BuildHudCanvas();
