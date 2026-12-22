<div align="center">

<img src="docs/assets/banner.svg?v=1.1.3" alt="LfsPad - Gamepad support for Live for Speed" width="100%" />

**English** | [Türkçe](docs/i18n/README.tr.md) | [Deutsch](docs/i18n/README.de.md) | [Français](docs/i18n/README.fr.md) | [Español](docs/i18n/README.es.md) | [Português (BR)](docs/i18n/README.pt-BR.md) | [Polski](docs/i18n/README.pl.md) | [Русский](docs/i18n/README.ru.md)

</div>

# LfsPad

LfsPad adds full gamepad support to **Live for Speed** (`0.8C38`-`0.8C45` and `0.8D`). It loads with the game as `dxgi.dll`, adds a **Gamepad** tab inside **Options -> Controls**, puts display, update, and language toggles under **Display** and **Misc**, and hides its menu overlay whenever you move the mouse or type on a keyboard.

The interface and setup utility ship in 8 languages: **English, Türkçe, Deutsch, Français, Español, Português (BR), Polski, and Русский**. By default LfsPad follows LFS's language (`Language=auto`), and you can pick a fixed language under **Options -> Misc**.

---

## Features

### Menus, garage, and text input
You can move through main menus, replays, server and mod lists, garage tabs, colours, and the 3D viewer with the D-pad or left stick. `LT` and `RT` page through long lists and adjust sliders faster (`Left`/`Right` adjusts sliders directly without entering them). Moving the right stick switches to a pointer that slows down over buttons (`R3` locks it on). Pressing `Y` jumps to the search box on Mods and Servers, and `Start` triggers the main confirm button on sub-screens.

When you move the mouse or press a key, the focus box, corner prompts, pointer ring, and auto-opened keyboard hide right away without affecting driving. Moving the controller brings focus back to the item under the cursor.

The on-screen keyboard matches the active language (QWERTY, Turkish Q, German QWERTZ, French AZERTY, Spanish/Portuguese accented QWERTY, Polish QWERTY, and Russian ЙЦУКЕН). It opens automatically in standard text dialogs, chat (`T`), Mods Search/Author, and Servers Search, and docks above bottom-edge fields so it does not cover what you type.

### Driving feel and haptics
Steering assist (`Balanced`, `Strong`, `Drift`, or `Off`) scales with speed and each car's wheelbase while keeping full steering lock for parking. Steering curves (`Soft`, `Extra soft`), steering and trigger deadzones, separate throttle and brake curves, optional Soft-ABS lockup assist, and four presets (`Road / GT`, `Formula`, `Drift`, `Raw`) are available in the **Driving & Pedals** tab.

Vibration reacts to RPM, shifts, tyre slip, lockups, and impacts using OutSim and InSim. Xbox One/Series controllers get Impulse Trigger rumble through `Windows.Gaming.Input`, and USB DualSense controllers get adaptive trigger resistance plus RPM/pit/ABS LED feedback.

### Shortcuts and controller layers
On track, the D-pad controls indicators and headlights by default. A customizable quick button plus D-pad runs four extra commands, and a short tap on `Back` (or holding without pressing D-pad) opens a sticky 4-tab Quick Hub (`Quick`, `Lights`, `View / HUD`, `Race & Pit`) with 38 LFS commands. Commands that interrupt a race (`enter_pits`, `reset_car`, `spectate`, votes) ask for a second press within 2 seconds.

An optional secondary modifier (`LB`, `RB`, `L3`, `R3`, or `Back`) and a long-press layer add 28 virtual DirectInput buttons (16 secondary, 12 long-press) that can be bound in LFS's native Controls screen.

### Loader and updates
LfsPad loads as `dxgi.dll`, so it does not conflict with `dinput8.dll` plugins. On unlisted LFS builds, an AoB scanner looks for the native Options offsets; if they cannot be found, menu hooks stay off while driving and the pointer still work. Update checks run over HTTPS to GitHub and verify SHA-256 checksums before installing.

---

## Installation

1. Close LFS, download `LfsPad-1.1.3-setup.exe` from [GitHub Releases](https://github.com/bervictus/LfsPad/releases/latest), and run it.
2. Pick your language at the top right if needed, then confirm your LFS folder (the one with `LFS.exe`).
3. Click **Install** (or **Update**), then start LFS. Your existing `LfsPad.ini` and bindings are kept, and `OutSim` in `cfg.txt` is turned on if it is currently set to `0`.

> [!NOTE]
> **Windows SmartScreen:** Because LfsPad is not signed with a commercial certificate, SmartScreen may warn on first run. Click **More info -> Run anyway**, or verify the `.exe` SHA-256 checksum on the release page first.

## Supported Builds & Controllers

| LFS Build | Status | Notes |
|---|---|---|
| **0.8C38 - 0.8C41, 0.8C43, 0.8C45, 0.8D** | Full support | Verified offsets for menus, garage, lists, and native Options |
| **Other / newer builds** | AoB fallback | Scans for native Options; skips unmatched hooks while driving and pointer stay on |

| Controller | Notes |
|---|---|
| **Xbox One / Series / 360 & XInput** | Plug and play over USB or wireless. Impulse Triggers work on Xbox One / Series via WGI. |
| **DualSense / DualShock 4** | USB and Bluetooth supported. USB is needed for adaptive triggers, RGB LED, and rumble. |
| **Other SDL3 / DirectInput pads** | Supported through SDL3 / XInput mapping and USB adapters; see [CONTROLS.md](CONTROLS.md). |

## Default Controls

| Action | Default | PlayStation |
|---|---|---|
| Move focus | `D-pad` or `Left Stick` | `D-pad` or `Left Stick` |
| Select / Back | `A` / `B` | `Cross` / `Circle` |
| Tabs / List paging | `LB` / `RB`, fast paging `LT` / `RT` | `L1` / `R1`, `L2` / `R2` |
| Pause / quick confirm | `Start` | `Options` |
| LfsPad settings | `Options -> Controls -> Gamepad` | `Options -> Controls -> Gamepad` |
| Pointer mode | Tilt `Right Stick`, or `R3` to lock | `Right Stick` / `R3` |
| On-screen keyboard / Search | `Y` (opens automatically on text fields) | `Triangle` |
| On-track lights & signals | `D-pad` (`Left/Right` signals, `Down` hazards, `Up` lights) | `D-pad` |
| Quick Hub (38 shortcuts) | Tap `Back` to toggle, or hold `Back` + `D-pad` | `Share/Create` |

## Documentation

Controls guide: [EN](CONTROLS.md) | [TR](KONTROLLER.md) | [DE](docs/i18n/CONTROLS.de.md) | [FR](docs/i18n/CONTROLS.fr.md) | [ES](docs/i18n/CONTROLS.es.md) | [PT-BR](docs/i18n/CONTROLS.pt-BR.md) | [PL](docs/i18n/CONTROLS.pl.md) | [RU](docs/i18n/CONTROLS.ru.md)

Technical docs: [ARCHITECTURE.md](ARCHITECTURE.md) | [CHANGELOG.md](CHANGELOG.md) | [VALIDATION.md](VALIDATION.md) | [SECURITY.md](SECURITY.md) | [LICENSE](LICENSE)
