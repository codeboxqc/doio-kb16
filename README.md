 


DOIO kb16b-02 V2 .json KB16-01

## 🚀 Quick Start

 # DOIO KB16 Studio

A fast, zero-bloat **C++17 + SDL3** live configurator, macro editor, RGB studio, and Windows tool launcher for the **DOIO KB16 / Megalodon Triple Knob Macropad** — with direct USB Raw HID (QMK / VIA) support.

No `map.exe`, no Python runtime, and no Administrator UAC required.

---

## Downloads (4 Platforms)

Grab the latest release ZIP for your platform from **[GitHub Releases](https://github.com/codeboxqc/doio-kb16/releases/latest)**:

| Platform | Package | Contents (3 files) |
| :--- | :--- | :--- |
| **Windows x64** | `DoioKB16Studio-windows-x64.zip` | `DoioKB16Studio.exe`, `SDL3.dll`, `default.json` |
| **Windows ARM64** | `DoioKB16Studio-windows-arm64.zip` | `DoioKB16Studio.exe`, `SDL3.dll`, `default.json` |
| **Linux x64** | `DoioKB16Studio-linux-x64.zip` | `DoioKB16Studio`, `libSDL3.so.0`, `default.json` |
| **Linux ARM64** | `DoioKB16Studio-linux-arm64.zip` | `DoioKB16Studio`, `libSDL3.so.0`, `default.json` |

---

## Features

- **Direct USB Raw HID Plug & Play** (`kb16_device.hpp`):
  - Auto-detects **DOIO KB16B-02 V2 (`5×7` matrix)** and **DOIO KB16-01 V1 (`4×8` matrix)** + QMK `doio/kb16/rev2`.
  - **Read**, **Default**, and **Flash** buttons with a 2.5s chipset transfer animation.
- **9 Layers (`L1`–`L9`)**:
  - Full QMK/VIA keycode support (`TO(0..9)`, `MO`, `TG`, `DF`, `OSL`, `TT`, modifiers, media, mouse, RGB, macros).
- **3 Rotary Knobs (`K1`, `K2`, `K3`)**:
  - Live click & turn animations, plus Consumer Control HID endpoint (`0x0C`) support.
- **Per-Key Custom Colors & Press Animations**:
  - Assign **Auto + 5 Colors** (`Red`, `Blue`, `Green`, `Gold`, `Purple`) and **5 Press Animations** (`Flash`, `Ripple`, `Bounce`, `Spark`, `Rainbow`) to any key or knob.
- **5. WIN RUN (100 Windows Tools)**:
  - Searchable list of 100 `.cpl` applets, `control /name ...` canonical commands, and system shortcuts.
  - **`Bind PC Run`** for instant launch on physical key press, or **`Set Macro+Key`** for standalone `Win+R` hardware macros.
- **Live Key Tester & Synth Chime**:
  - Real-time hardware matrix polling + pentatonic audio feedback.

---

## Building from Source

### Windows (Visual Studio 2022 + vcpkg)
```powershell
vcpkg install sdl3:x64-windows
cmake -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Release
```

### Linux (Ubuntu / Debian)
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```


Preview editor
 <img width="1164" height="710" alt="11" src="https://github.com/user-attachments/assets/ab2805ef-ac2c-41a0-9a4a-db32ae9023d4" />



test working 
<img width="1000" height="450" alt="1776947733886" src="https://github.com/user-attachments/assets/ba0f86a5-d285-4792-b108-a1c55ca763b6" />
<img width="1000" height="450" alt="1776947733913" src="https://github.com/user-attachments/assets/a4bae8e6-8fd8-40eb-b979-9c61ddc5fc55" />

 
