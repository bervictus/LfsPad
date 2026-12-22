# LfsPad controller guide

[Home](README.md) | **EN** | [TR](KONTROLLER.md) | [DE](docs/i18n/CONTROLS.de.md) | [FR](docs/i18n/CONTROLS.fr.md) | [ES](docs/i18n/CONTROLS.es.md) | [PT-BR](docs/i18n/CONTROLS.pt-BR.md) | [PL](docs/i18n/CONTROLS.pl.md) | [RU](docs/i18n/CONTROLS.ru.md)

The **Controller icons** setting (**Options -> Display**) turns the corner button prompts on or off. Binding, shortcut, and confirmation prompts still show as plain text when icons are off.

## Menus and text entry

| Action | Default control |
|---|---|
| Move between items | D-pad or left stick |
| Select / go back | A / B |
| Change tabs or turn a page | LB / RB (tabs and lists), LT / RT for fast list paging |
| Adjust sliders | Left / Right (1x), LT / RT (4x) |
| Open race menu / quick confirm | Start (clicks OK / Go directly on Track, Garage, and Server sub-screens) |
| Open LfsPad settings | **Options -> Controls -> Gamepad** |
| Switch to the pointer | Tilt the right stick (D-pad or left stick returns to focus) or press R3 to lock/toggle. Hovering a button slows the cursor. Click with A, right-click with X, hold A to drag, scroll with D-pad or LT/RT. |
| Switch to keyboard / mouse | Moving the mouse or typing hides the gamepad menu overlay without affecting driving. Touching the controller puts focus back on the hovered item. |
| Type / quick search | Y jumps to Search on Mods and Servers. In other fields, Y opens the keyboard or toggles case, X deletes a character, and Start submits. |

On PlayStation controllers, Cross, Circle, Square, and Triangle match A, B, X, and Y. L1/R1 are the bumpers, L2/R2 are the triggers, Options is Start, and Share or Create is Back (Start and Select on Sixaxis and DualShock 3).

In **Options -> Controls -> Gamepad**, all settings sit in four tabs switched with **LB/RB**:
- **General & Haptics**: controller slot, menu deadzone, cursor speed, driving vibration, vibration preset, trigger haptics, and LED.
- **Driving & Pedals**: driving preset, steering assist/curve/deadzone, throttle and brake curves, trigger deadzone, and Soft-ABS.
- **Shortcuts**: quick actions button, secondary layer, long-press layer, driving shortcuts mode, and the 8 shortcut slots.
- **Menu Buttons**: the 8 menu bindings.

The panel on the right shows help for the focused option, status info, and quick buttons (**X** tests vibration, jumps category, or starts capture; **Y** resets defaults). Telemetry HUD and Controller icons are under **Options -> Display**. Update checking and the **Language** selector (**Auto**, EN, TR, DE, FR, ES, PT-BR, PL, RU) are under **Options -> Misc**. LfsPad defaults to `Language=auto` (follows LFS's language) and writes changes to `LfsPad.ini` immediately (sliders save after a brief pause). The on-screen keyboard follows the active language (QWERTY, Turkish Q, German QWERTZ, French AZERTY, Spanish/Portuguese accented QWERTY, Polish QWERTY, and Russian ЙЦУКЕН). Driving bindings stay in LFS's own **Options -> Controls** sub-tabs.

## Button bindings

Open the **Menu Buttons** tab with **LB/RB**, highlight an action, press A or X (or click **Assign**), release all buttons, then press the new button. You can also cycle buttons with Left/Right or the `<`/`>` arrows, reset with **Y** (or **Reset defaults**), and leave the tab with **B**. You can assign A, B, X, Y, LB, RB, Start, Back, R3, L3, or any D-pad direction. If you bind a D-pad direction to a menu action, use the left stick to move around. Picking a specific controller slot requires that controller to be connected.

For driving bindings, open LFS's **Options -> Controls -> Buttons 1 / 2**, pick the controller slot for the action, release the button that opened it, and press a D-pad direction.

## Garage and lists

Switch tabs with LB/RB. Pick a setup, colour, or skin with Up/Down, then press A. Hold a direction at the edge to scroll. Adjust colour sliders directly with Left/Right (1x) or LT/RT (4x). In the 3D viewer, rotate with the right stick, zoom with LT/RT, and return to the garage with B. After Alt+Tab or a reconnect, release the sticks and triggers before continuing.

In replay, server, and mod lists, hold Up/Down to scroll faster or use LB/RB to turn a page.

## On track

You have three ways to trigger LFS keyboard shortcuts while driving:

- Direct D-pad: by default, `Left` toggles Left indicator (`7`), `Right` Right indicator (`8`), `Down` Hazard lights (`9`), and `Up` Headlights low/off (`3`).
- Quick button + D-pad chord: choose the **Quick actions** button under **Shortcuts** (`Off, Back, L3, R3, A, B, X, Y, LB, RB`). Hold it with `Up` for headlight flash, `Down` for low/high beam, `Left` for front fog lights, and `Right` for rear fog light.
- Sticky 4-tab Quick Hub: holding `Back` + D-pad fires chords right away; a short tap (or holding 0.35 s without D-pad) toggles the Quick Hub open or closed. Tab 0 (**Quick**) holds 8 favorites (Camera, Mirror, Pit info, Headlights, Hazards, Ignition, Pit limiter, Auto/manual gears). Switch between **Quick**, **Lights**, **View / HUD**, and **Race & Pit** with **LB/RB**, move with D-pad or right stick up/down, run with **A**, and close with **B** or **Back**.

The catalog has 38 commands covering lights (sidelights, extra light, all off), views (`F9`-`F12`, Forces `F`, Suspension `Shift+L`, Race positions `Ctrl+Tab`, HUD toggle `Shift+F`, Free view `Shift+U`, Screenshot `Ctrl+S`), Auto/Manual gears (`Shift+G`), chat (`T`/`H`), sound (`Shift+N`), pit limiter, ignition, and race votes (`Shift+R/Q/X`). Indicators and hazards turn off when pressed a second time. Green dots show active `IS_AII ShowLights` states. Commands that end or interrupt a race (`enter_pits`, `reset_car`, `spectate`, `vote_*`) need a second press within 2 seconds.

Under **Shortcuts**, **Secondary layer** (`Off, LB, RB, L3, R3, Back`) exposes 16 extra DirectInput buttons (`Mod + A/B/X/Y/LB/RB/L3/R3/D-pad/Right stick`) for LFS's Controls screen without releasing already-held buttons like the clutch; keep it separate from Quick actions. **Long-press layer** (`Off, A / B / X / Y, All buttons`) keeps short taps normal and turns a 0.32 s hold into a separate `Hold+...` button. **Driving shortcuts** switches between **D-pad + chord**, **Chord only** (good if you bound D-pad natively in LFS), and **Off**. Press **X** on a shortcut slot to jump between categories.

## Driving feel and haptics

Open the **Driving & Pedals** tab (or cycle **Driving preset** through **Road / GT**, **Formula**, **Drift**, and **Raw**) to set **Steering deadzone** (`0-25%`), separate **Throttle/Brake curves** (`Linear`, `Soft`, `Progressive`), **Trigger deadzone** (`0-15%`), and **Soft-ABS assist** (needs **Split pedals** on).

Vibration settings live in **General & Haptics**: **Vibration preset** (`Balanced`, `Grip & brake`, `Full`), **Trigger haptics** (USB DualSense adaptive triggers and Xbox Impulse Triggers via `Windows.Gaming.Input`), and **Controller LED** (RPM, pit limiter, ABS). On DualSense and DS4, adaptive triggers and LED need USB because enhanced Bluetooth reports stay disabled so LFS DirectInput keeps working.

If the active controller disconnects during a solo race, reconnect and confirm to resume. Online races keep running. In a replay, A pauses or plays, LT/RT seek 5 seconds back/forward, and B or Start opens the replay menu.

## Vibration and telemetry HUD

In **General & Haptics -> Driving vibration**, change strength with Left/Right or the slider and press X (or click **Test vibration**) to test it. Default is 50%, and 0% turns it off. The test result appears in the right-hand status line. With several pads connected in **Auto**, vibration goes to whichever pad is steering or pressing pedals; pick a fixed slot on **Controller** if needed.

XInput and SDL gamepad vibration are supported, along with force-feedback rumble for a single unmapped DirectInput gamepad when its driver allows it. PlayStation pads need USB for vibration. Engine RPM, shifts, slip, and impacts drive the motors, and OutSim adds wheel and suspension detail when enabled (Setup turns on `OutSim Mode 2` in `cfg.txt` if it finds `OutSim Mode 0`).

Turn on **Telemetry HUD** under **Options -> Display** to show the RPM shift bar, gear (`R/N/1..7`), steering assist limit/countersteer bar, front lockup indicator, and `PIT`/`ABS` badges.

## Steering assist and curves

In **Driving & Pedals -> Steering assist**, choose **Balanced**, **Strong**, **Drift**, or **Off**. **Balanced** keeps full lock for parking and reversing, preserves small stick movements at speed, and softens larger inputs when the front tyres start to scrub. **Strong** assists more, and **Drift** widens countersteer support during sustained slides.

LfsPad compares stick movement against the steering angle reported by LFS, or learns from steady corners when the angle is missing. Countersteer eases off as the slide straightens, and deliberate steering into the slide opens the full range again.

**Steering curve** is separate: **Soft** and **Extra soft** flatten small movements near the center of the left stick. Both settings work together on one connected gamepad steering with the left stick.

## Multiple controllers

If more than one controller is connected, pick the input source on the **Controller** row in **General & Haptics**. Separate synthetic sliders require one active controller matched to LFS's DirectInput device.
