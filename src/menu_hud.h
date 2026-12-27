#pragma once

#include "fh2mod.h"
#include "badge.h"

#include <windows.h>
#include <string>

// Shows the counter in the menus with the game's own UI: the pause menu, the map and
// every other page with the game's top bar, and the walk-in garage. The bars' templates
// are in one shared file, which this adds the counter to (platform 2.10.0 and later).
class MenuHud {
public:
    // From fh2mod_init only, with the settings loaded: margins and box opacity are
    // written into the file, so they follow a change from the next launch.
    bool Init(const FH2ModApi* api, FH2Mod* mod);

    // A few times a second or more, from one thread. `menusUp`: no driving HUD on
    // screen; otherwise the menus' texts are left as they are.
    void Update(bool visible, bool menusUp);

private:
    const FH2ModApi* m_api = nullptr;
    FH2Mod* m_mod = nullptr;
    DWORD m_lastText = 0;
};

extern MenuHud g_MenuHud;

// Adds the counter to Shared_Bars.xaml's bar templates. False, with `xaml`
// untouched, if the file isn't as expected.
bool AddCounterToBars(std::string& xaml);
