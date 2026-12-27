# ShowFPS

A real-time, hardware-accurate in-game FPS and frametime counter mod for **Forza Horizon 2** on PC, built on the [FH2 Mod Platform](https://github.com/Trinculo54/fh2-mod-platform) for the Azimuth compatibility layer.

![C++](https://img.shields.io/badge/language-C%2B%2B20-blue.svg)
![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey.svg)
![License](https://img.shields.io/badge/license-MIT-green.svg)

---

## Features

- **Real-Time FPS & GPU Utilization:** Displays current framerate alongside real-time GPU load percentage in the modern gaming format (e.g. `60 GPU: 84%`).
- **Universal GPU Support:** Combines high-speed NVML (NVIDIA) with universal Windows Performance Counters (PDH) fallback for AMD Radeon, Intel Arc, and integrated GPUs.
- **Hardware-Accurate Timing:** Hooks directly into `IDXGISwapChain::Present` and `IDXGISwapChain1::Present1` using the platform's MinHook integration, measuring exact delta times and frame rates between GPU presentation calls.
- **Customizable HUD Layout:** Tight, modern margins placed right against the screen border so it sits neatly out of the way of the in-game CR counter and HUD elements.
- **Background Pill or Transparent Text:** Option to show a translucent rounded pill badge or text only.
- **Customizable Font Size & Text Colors:** Choose between font sizes (12px to 32px) and text colors (Pure White, Emerald Green, Amber Gold, Cyan, Coral Red, or Dynamic color by framerate).
- **In-Game Settings Integration:** Seamlessly integrated into the game's native menu under **Pause > Settings > MODS**:
  - **Show FPS Counter:** Toggle counter visibility
  - **Show GPU Usage (%):** Toggle GPU load percentage display (e.g. `60 GPU: 84%`)
  - **Show Frame Time (ms):** Display frametime next to FPS (e.g. `60 GPU: 84%  16.6 ms`)
  - **Show Background Box:** Toggle background box on/off (off = text only)
  - **Font Size (Slider):** Adjust text size from 12 to 32 pixels
  - **Text Color Preset (Slider):** 0=White, 1=Green, 2=Yellow, 3=Cyan, 4=Red
  - **Dynamic Color by FPS:** Color text by framerate ($\ge$ 50 Green, 30–49 Yellow, < 30 Red)
  - **Corner Position:** Switch between Top-Right and Top-Left
  - **Detailed Decimal FPS:** Toggle integer vs. decimal precision (e.g. `59.8 GPU: 84%`)
- **Quick Hotkey:** Press **F11** anytime while driving to toggle the counter on and off instantly.
- **Drawn by the Game's Own UI:** No overlay window. While driving, the counter is part of the game's HUD, through the platform's HUD layer, and gives way while another mod's HUD layer is on screen. In the pause menu, the garage, the map and the other menus with the game's top bar, it's part of the menu itself.
- **Needs FH2 Mod Platform 2.10.0**, included in the release. The menus' counter replaces `UI\Resources\Anthem\Shared_Bars.xaml`, so another mod that replaces that file can't be combined with it.
- **Translated:** The MODS page follows the game's language: Czech, Dutch, French, German, Hungarian, Italian, Japanese, Korean, Polish, Portuguese (Brazil), Russian, Spanish and Traditional Chinese. See [Translations](#translations).
- **Persistent Configuration:** Saved in `ShowFPS\ShowFPS.ini` next to `azimuth.exe`.

---

## Installation

1. Download or build the release files.
2. Extract the files into your **Azimuth** game folder (the folder containing `azimuth.exe`):

```text
azimuth.exe
DWrite.dll                  <-- The FH2 Mod Platform
fh2-mods/
  ShowFPS.dll               <-- The ShowFPS mod DLL
  ShowFPS.ini               <-- Configuration file (together with the DLL)
fh2ff-mods/
  ShowFPS.dll               <-- The same two files, for Forza Horizon 2 Presents Fast & Furious
  ShowFPS.ini
LICENSE-MinHook.txt
```

3. Launch the game through Azimuth. The FPS counter will appear in the top-right corner.
4. Press **F11** to toggle the counter at any time, or configure options under **Pause > Settings > MODS**.

---

## Configuration (`ShowFPS.ini`)

Settings can be changed either via the in-game **MODS** menu or by editing `fh2-mods\ShowFPS.ini`:

```ini
[ShowFPS]
; 1 = Show the counter, 0 = Hide it
Enabled=1

; 1 = Show GPU utilization percentage (e.g. 60 GPU: 84%), 0 = Hide GPU usage
ShowGpuUsage=1

; 1 = Show frametime in ms, 0 = Hide frametime
ShowFrameTime=0

; 1 = Show translucent background pill, 0 = Text only
ShowBackground=1

; Corner Position: 0 = Top-Left, 1 = Top-Right, 2 = Bottom-Right, 3 = Bottom-Left
Position=1

; 1 = Decimal FPS (e.g., 59.8 FPS), 0 = Integer FPS (e.g., 60 FPS)
Detailed=0

; Text Color Preset: 0=White, 1=Green, 2=Yellow, 3=Cyan, 4=Red, 5=Dynamic
TextColorPreset=0

; 1 = Color text dynamically based on FPS, 0 = Use preset color
DynamicColor=0

; Font size in pixels (default 16, range 12 to 32)
; Sizes and margins are for a 1920x1080 screen and scale with the resolution.
; In the menus, a change to the margins or to BgAlpha shows from the next launch
FontSize=16

; Distance from screen border in pixels
MarginX=8
MarginY=6

; Background pill opacity (0 = transparent to 255 = solid, default 220)
BgAlpha=220

; Update interval in milliseconds (default 250 ms)
UpdateIntervalMs=250

; Virtual Key Code for toggle hotkey (122 = 0x7A = VK_F11)
ToggleHotkey=122
```

---

## Building from Source

### Prerequisites

- **CMake** 3.20 or newer
- **[llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases)** (ucrt, x86_64) with its `bin` folder in `PATH`. The platform can't be built with Visual Studio's compiler
- **Ninja**
- Git

### Build Instructions

```powershell
# Clone with submodules (for the FH2 Mod Platform)
git clone --recurse-submodules https://github.com/BartholomewHo/ShowFPS.git
cd ShowFPS

# Configure build
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_TOOLCHAIN_FILE=platform/cmake/mingw-w64-x86_64.cmake"

# Build Release binary and package distribution
cmake --build build --target dist
```

After building, the ready-to-use release folder is located in `build/dist/`.

When a release is published, GitHub Actions builds it and adds the zip. The version is set in one place, `project()` in `CMakeLists.txt`; use the same number for the release's tag.

---

## Translations

The translations are in `l10n/*.po`, one file per language, and can be edited with [Poedit](https://poedit.net) or a text editor. They were written with machine help, so corrections are welcome. After changing one, or an English text in `src/showfps.cpp`, run (needs Python 3):

```bash
python platform/tools/l10n/extract.py --domain ShowFPS src
python platform/tools/l10n/po2inc.py src/showfps_l10n.inc showfps_translations l10n/*.po
```

Commit the results too: the release build stops if they are out of date. The second command needs a shell that expands `*.po`, such as Git Bash. The platform's [translation guide](platform/docs/translating.md) has the length limits and the supported languages.

---

## Architecture Overview

```mermaid
flowchart TD
    A[Azimuth / FH2 Launch] --> B[DWrite.dll Platform Loader]
    B --> C[fh2-mods/ShowFPS.dll]
    C --> D[fh2mod_init Entry Point]
    D --> E[Register Mod with FH2ModApi]
    D --> F[Register In-Game Settings: Pause > Settings > MODS]
    D --> G[Load Config ShowFPS.ini]
    D --> H[Spawn Background Worker Thread]
    H --> I[Hook IDXGISwapChain::Present via MinHook]
    H --> J[Display Thread]
    I --> K[Count Frames & QueryPerformanceCounter]
    K --> L[Calculate FPS & Frametime ms]
    J --> M[Driving HUD Layer, or the Menus' Top Bar]
    M --> N[Display on Screen at Selected Corner]
```

---

## License

Released under the [MIT License](LICENSE).  
Includes [MinHook](https://github.com/TsudaKageyu/minhook) by Tsuda Kageyu, licensed under the BSD 2-Clause License (see `LICENSE-MinHook.txt`).
