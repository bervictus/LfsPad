<div align="center">

<img src="docs/assets/banner.svg" alt="LfsPad - Native gamepad support for Live for Speed" width="100%" />

[🇹🇷 Türkçe](README.md) · **🇬🇧 English**

<p>
  <a href="https://github.com/bervictus/LfsPad/releases/latest">
    <img src="https://img.shields.io/github/v/release/bervictus/LfsPad?label=Release&color=41FFC4&labelColor=0D1520" alt="Latest Release" />
  </a>
  <a href="https://github.com/bervictus/LfsPad/releases">
    <img src="https://img.shields.io/github/downloads/bervictus/LfsPad/total?label=Downloads&color=DAFF57&labelColor=0D1520" alt="Total Downloads" />
  </a>
  <img src="https://img.shields.io/badge/LFS-0.8C38%E2%80%930.8C41%20%C2%B7%200.8C43-D26220?labelColor=0D1520" alt="Supported LFS Builds" />
  <img src="https://img.shields.io/badge/Windows-32--bit-2B6CB0?labelColor=0D1520" alt="Windows 32-bit" />
  <img src="https://img.shields.io/badge/XInput%20%C2%B7%20PlayStation%20%C2%B7%20SDL3-38A169?labelColor=0D1520" alt="Controller Support" />
  <a href="LICENSE">
    <img src="https://img.shields.io/github/license/bervictus/LfsPad?label=License&color=68A8FF&labelColor=0D1520" alt="MIT License" />
  </a>
</p>

**Full controller support for Live for Speed — from menus and the garage to RFS and on-track driving.**  
Launch races, adjust car setups and colours, type with the on-screen keyboard, and drive with speed-sensitive steering assist and rumble. LfsPad loads automatically with LFS.

<p>
  <a href="https://github.com/bervictus/LfsPad/releases/latest"><strong>⬇️ Download Latest Release</strong></a> ·
  <a href="#quick-install">Install</a> ·
  <a href="#highlights">Highlights</a> ·
  <a href="#supported-builds--controllers">Controllers</a> ·
  <a href="#quick-controls">Controls</a> ·
  <a href="#documentation">Docs</a>
</p>

</div>

---

## Highlights

<table>
  <tr>
    <td width="50%" valign="top">
      <h3>🎛️ Native 3-Column Settings Menu</h3>
      Integrated directly into <strong>Options → LfsPad</strong> (or <code>LT + RT</code> in any menu) with <strong>GENERAL</strong>, <strong>DRIVING</strong>, and <strong>SHORTCUTS &amp; VERSION</strong> rows, native draggable sliders, and a right-hand <strong>SETTINGS</strong> action column.
    </td>
    <td width="50%" valign="top">
      <h3>🧭 Complete Menu, Garage &amp; RFS Control</h3>
      Navigate every screen, list, and slider with the D-pad or left stick. Click <strong>R3</strong> for a mouse pointer, or press <strong>LB + RB</strong> for the RFS pointer when RFS is installed.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>🏎️ Steering Assist, Drift Mode &amp; Dual Deadzones</h3>
      Keeps full lock when parking while scaling Ackermann targets to each car’s real wheelbase (<em>Balanced</em> / <em>Strong</em> / wide-angle <em>Drift</em>), <em>Soft</em> / <em>Extra soft</em> response curves, an independent <strong>Steering deadzone</strong>, and <strong>Auto car profiles</strong>.
    </td>
    <td width="50%" valign="top">
      <h3>📳 Vibration Presets, Brake Lockup &amp; Pad Check</h3>
      OutSim and InSim rumble driven by RPM, shifts, tyre slip, <strong>front brake lockup (ABS)</strong>, and impacts with <em>Balanced</em> / <em>Grip &amp; brake</em> / <em>Full</em> presets, separate <code>LT</code>/<code>RT</code> sliders, and a guided <strong>Test controller</strong> screen.
    </td>
  </tr>
  <tr>
    <td width="50%" valign="top">
      <h3>⚡ Shortcuts, Lights &amp; Keyboard</h3>
      Direct on-track <strong>D-pad</strong> signals &amp; headlights, all <strong>50 LFS keyboard shortcuts</strong> (flash, pit limiter, ignition, reset, F1–F8 messages, lights, HUD) via a sticky <strong>Back + LB/RB</strong> quick hub, 3 player profiles, and a <strong>Y</strong>-triggered <strong>English QWERTY / Turkish Q</strong> keyboard.
    </td>
    <td width="50%" valign="top">
      <h3>🔄 Verified Updater &amp; Driving HUD</h3>
      SHA-256 verified GitHub updates from inside LFS, automatic solo-race pause on disconnect, and a transparent <strong>Driving HUD</strong> showing <em>Input</em> axes and live steering assist / 4-wheel slip <em>Telemetry</em>.
    </td>
  </tr>
</table>

---

## In-Game Settings Layout

<div align="center">
  <img src="docs/assets/settings-preview.svg" alt="LfsPad native 3-column Options page layout" width="96%" />
  <br />
  <sub><em>Layout diagram of the native 3-column <strong>Options → LfsPad</strong> screen.</em></sub>
</div>

---

## Quick Install

1. **Close LFS** and download `LfsPad-<version>-rfs-setup.exe` from the [Latest Release page](https://github.com/bervictus/LfsPad/releases/latest).
2. Choose **English** or **Türkçe** at the bottom left, click **Next**, and confirm the detected folder (or click **Browse** to select the folder containing `LFS.exe`).
3. Click **Install** (or **Update** if LfsPad is already installed) and launch LFS. Your bindings and settings are preserved.

> [!TIP]
> **In-game updates on 0.4.0+:** LfsPad checks GitHub on launch (outside races) and offers one-click verified installation, or you can trigger a check anytime via **SETTINGS → Check updates**.

<details>
<summary><strong>🎮 Setting up separate Throttle (RT) and Brake (LT) axes</strong></summary>

1. In LFS **Options → Controls**, set throttle and brake axes to **separate**.
2. Open **Axes / FF**, assign throttle to **Slider 0** (`RT`) and brake to **Slider 1** (`LT`), and set both directions to normal.
3. Squeeze both triggers together and verify both bars move independently. If sliders are unavailable, use the native axes listed by LFS.

</details>

<details>
<summary><strong>📦 Manual ZIP install, uninstall, and remote InSim option</strong></summary>

With LFS closed, unzip `LfsPad-<version>-rfs-win32.zip` and run PowerShell from the extracted folder:

```powershell
# Fresh install
./tools/install.ps1 -GameDirectory 'C:\LFS'

# Update existing install
./tools/install.ps1 -GameDirectory 'C:\LFS' -Update

# Uninstall (preserves LfsPad.ini and RFS files)
./tools/uninstall.ps1 -GameDirectory 'C:\LFS'
```

- LfsPad uses the InSim port in your LFS startup script and binds to `127.0.0.1` by default. For a remote InSim client, set `AllowRemoteInSim=1` under `[General]` in `LfsPad.ini` and restart LFS.

</details>

<details>
<summary><strong>🔁 RFS compatibility &amp; upgrading from 0.2.0</strong></summary>

- LfsPad loads via `dxgi.dll` so RFS can freely update its own `dinput8.dll` loader without conflict.
- If you installed the initial `0.2.0` release, run the latest setup EXE once and click **Update** to migrate cleanly.

</details>

---

## Supported Builds & Controllers

### Live for Speed (32-bit Windows)

| LFS Build | Status | Notes |
|---|---|---|
| **0.8C38** | Full support | Verified menu, garage, list, native Options, and auto-clutch profiles |
| **0.8C39** | Full support | Full verified RVA profile (`src/lfs_profile.hpp`) |
| **0.8C40** | Full support | Full verified RVA profile (`src/lfs_profile.hpp`) |
| **0.8C41** | Full support | Full verified RVA profile (`src/lfs_profile.hpp`) |
| **0.8C43** | Full support | Full verified RVA profile (`src/lfs_profile.hpp`) |
| Other / newer builds | AoB + Safe fallback | Scans code signatures to locate native Options; disables patches safely if unmatched while driving &amp; cursor stay active |

### Controllers

| Controller | Connection &amp; Notes |
|---|---|
| **Xbox &amp; XInput controllers** | Plug and play. On a **Logitech F710**, set the rear switch to **X**. |
| **Gamepads supported by SDL3** | USB or Bluetooth support depends on the controller and Windows driver. |
| **DualShock 4 / DualSense / Edge** | USB or Bluetooth; use USB for vibration with a compatible driver. |
| **Sixaxis &amp; DualShock 3** | Requires a compatible Windows driver (see [CONTROLS.md](CONTROLS.md#older-controllers) for Sony's `sixaxis.sys`). |
| **PS1 &amp; PS2 controllers** | Requires a USB adapter with a supported button and axis mapping. |

> [!NOTE]
> The Logitech F710 has been tested in live LFS sessions, while PlayStation layouts and triggers were verified with virtual controllers. See [VALIDATION.md](VALIDATION.md) for the full automated and hardware test record.

---

## Quick Controls

| Action | Default Control | PlayStation |
|---|---|---|
| Move between items | `D-pad` or `Left Stick` | `D-pad` or `Left Stick` |
| Select / Go back | `A` / `B` | `Cross` / `Circle` |
| Switch tabs / settings columns | `LB` / `RB` | `L1` / `R1` |
| Open pause menu | `Start` | `Options` |
| **Toggle LfsPad Settings** | Hold `LT + RT` in a menu | Hold `L2 + R2` |
| Screen shortcuts | `Back + D-pad` | `Share/Create + D-pad` |
| Pointer mode | `R3` (click right stick) | `R3` |
| On-screen keyboard | `Y` | `Triangle` |
| RFS mouse pointer | `LB + RB` | `L1 + R1` |
| On-track signals &amp; headlights | `D-pad` (`←/→` indicators, `↓` hazards, `↑` lights) | `D-pad` |
| All 50 LFS driving keyboard shortcuts | Hold `Back` + `D-pad` or `LB/RB` tabs in Quick menu | `Share/Create` + `D-pad` / `L1/R1` |

Read the complete **[Controller &amp; Shortcut Guide (CONTROLS.md)](CONTROLS.md)** for shortcut editing, player profiles, button remapping, steering assist details, and developer diagnostics.

---

## Build from Source

<details>
<summary><strong>🛠️ Building the DLL and setup EXE on Windows (CMake + Ninja)</strong></summary>

With CMake and Ninja installed on Windows, open PowerShell in the repository root and run:

```powershell
./tools/build.ps1
./tools/build-setup.ps1
```

Outputs and the `.exe` installer are written to `artifacts/`.

</details>

---

## Documentation

| Document | Description |
|---|---|
| 📘 [CONTROLS.md](CONTROLS.md) / [KONTROLLER.md](KONTROLLER.md) | Full controller guide, shortcuts, profiles, steering assist, vibration, and input display (EN / TR) |
| 🏗️ [ARCHITECTURE.md](ARCHITECTURE.md) | Loader chain, InSim/OutSim telemetry, native LFS Options integration, and module layout |
| 📋 [CHANGELOG.md](CHANGELOG.md) | Release history from `v0.1.0` to `v0.12.0` |
| ✅ [VALIDATION.md](VALIDATION.md) | Automated core, virtual gamepad, and installation verification logs |
| 🔒 [SECURITY.md](SECURITY.md) | Local InSim binding, SHA-256 verified update checks, and vulnerability reporting |
| ⚖️ [LICENSE](LICENSE) | MIT License (third-party licenses are bundled in releases) |
