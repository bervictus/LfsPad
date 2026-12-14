# LfsPad controller guide

[Home](README.en.md) · [Türkçe](KONTROLLER.md) · **English**

The **Controller icons** setting (**Options → Display**) shows or hides the routine corner prompts. Binding, shortcut and confirmation prompts still use plain text when icons are off.

## Menus and text entry

| Action | Default control |
|---|---|
| Move between items | D-pad or left stick |
| Select / go back | A / B |
| Change tabs or turn a page | LB / RB (tabs & lists) · LT / RT for fast list paging |
| Adjust sliders faster | Left / Right (accelerates when held) · LT / RT for fast steps |
| Open the race menu | Start |
| Open LfsPad settings | **Options → Controls → Gamepad** sub-tab |
| Switch to the pointer | Move the right stick (auto-cursor; D-pad/left stick returns to focus) or click R3 to lock/toggle. Hovering over a button softens speed. Click with A, right-click with X, hold A to drag, scroll with D-pad or LT/RT. |
| Switch to keyboard / mouse | Moving the mouse or typing automatically hides the gamepad menu overlay without affecting driving; touching the controller resumes focus on the hovered item. |
| Type | Y opens the keyboard or changes case. X deletes a character. Start submits the text. |

On PlayStation, use Cross, Circle, Square and Triangle for A, B, X and Y. L1/R1 are the shoulder buttons and L2/R2 are the triggers. Use Options for Start and Share or Create for Back. Sixaxis and DualShock 3 use Start and Select.

Open **Options → Controls → Gamepad**. The left/middle column covers **GENERAL** and **DRIVING** settings (including native sliders); **LB/RB** switches between that column and the right **SETTINGS** action column. Telemetry HUD and Controller icons live under **Options → Display**, and auto-update and version checking live under **Options → Misc**. LfsPad automatically follows Live for Speed's UI language and saves every change to `LfsPad.ini` immediately (with a short debounce while dragging sliders). Manage driving bindings in LFS's native **Options → Controls** sub-tabs.

## Button bindings

To change a button, open **Button bindings** in the right column, highlight its action, press A or X (or click **Assign**), release all buttons and press the new button. You can also cycle buttons with left/right or the `<`/`>` arrows, reset with **Reset defaults**, and return with **Back** (or **B**). There are 8 menu actions (A, B, X, Y, LB, RB, Start, Back, R3, L3, or any D-pad direction). Use the left stick to navigate when a D-pad direction is assigned to an action. Changes are saved automatically; selecting a specific controller slot requires that controller to be connected.

For driving bindings, open the game's **Options → Controls → Buttons 1 / 2**. Select the controller binding for the action, release the button that opened it, then press a D-pad direction.

## Garage and lists

Change tabs with LB/RB. Pick a setup, colour or skin with up/down, then press A. Hold a direction at the edge to scroll the selected list. On a colour slider, press A, adjust with left/right, then press A or B to leave the slider. In the viewer, rotate the car with the right stick, zoom out with LT or in with RT, and return to the garage with B. After switching windows or reconnecting, release the stick and triggers before continuing.

In replay, server and mod lists, hold up/down to scroll faster or use LB/RB to turn a page.

## On track

While driving **on track**, you have three fast ways to trigger LFS keyboard shortcuts:

- **Direct D-pad (signals & headlights):** By default on track, `←` toggles the Left indicator (`7`), `→` Right indicator (`8`), `↓` Hazard lights (`9`), and `↑` Headlights low/off (`3`).
- **Quick-button + D-pad chord (customizable trigger):** Pick your preferred **Quick actions** button in **DRIVING → Quick actions** (`Off, Back, L3, R3, A, B, X, Y, LB, RB`). Hold that button + `↑` Headlight flash, `↓` low/high beam, `←` front fog lights, and `→` rear fog light.
- **4-tab sticky Quick Hub (`Back` + `LB/RB`):** Hold `Back` (0.28 s) and tilt the right stick for **Camera (`↑`)**, **Mirrors (`←`)**, or **Pit info (`→`)** on release — or press **LB/RB** to switch across **Quick**, **Lights**, **View / HUD**, and **Race & Pit**. Switching to any list tab locks the panel open so you can release `Back` and select with **D-pad + A** (**B** or **Back** closes).
- **38 commands, live dots & `2x` guard:** Covers lights (including sidelights, extra light, and all-off), views (`F9–F12`, Forces `F`, Suspension `Shift+L`, Race positions `Ctrl+Tab`, HUD toggle `Shift+F`, Free view `Shift+U`, Screenshot `Ctrl+S`), Auto/Manual gears (`Shift+G`), Chat (`T`/`H`), Sound (`Shift+N`), pit limiter, ignition, and race votes (`Shift+R/Q/X`). Indicators/hazards toggle OFF automatically on repeat presses, live green dots reflect active `IS_AII ShowLights` status, and race-ending commands (`enter_pits`, `reset_car`, `spectate`, `vote_*`) require a `2x` repeat press within 2 seconds.

In settings, **DRIVING → Quick actions** picks the Quick button (`Off, Back, L3, R3, A, B, X, Y, LB, RB`), **DRIVING → Secondary layer** picks an optional secondary chord modifier (`Off, LB, RB, L3, R3, Back` — expose `16` secondary DirectInput buttons `Mod + A/B/X/Y/LB/RB/L3/R3/D-pad/Right stick` for any LFS control in **Options → Controls** without disturbing pre-held buttons like clutch; keep separate from Quick actions), **DRIVING → Long-press layer** (`Off, A / B / X / Y, All buttons` — short tap fires normal binding, holding `0.32s` fires a separate `Hold+...` virtual button for any LFS control), and **DRIVING → Driving shortcuts** switches between **D-pad + chord**, **Chord only** (recommended if you bound D-pad natively in LFS), and **Off**, while **Driving shortcuts** on the right remaps all 8 slots (**X** jumps categories cleanly).

### Driving feel & hardware haptics
Open **Driving feel & haptics** from the main right column (or apply **Road / GT**, **Formula**, **Drift**, or **Raw** presets in one click) to configure **Steering deadzone** (`0–25%`), independent **Throttle/Brake curves** (`Linear / Soft / Progressive`), **Trigger deadzone** (`0–15%`), optional **Soft-ABS lockup assist** (requires **Split pedals** enabled), **Vibration preset** (`Balanced / Grip & brake / Full`), **Trigger haptics** (USB DualSense adaptive triggers and Xbox Impulse Triggers via `Windows.Gaming.Input`), and **RGB shift/pit/ABS LED**. DualSense/DS4 adaptive triggers and LED require USB because enhanced Bluetooth reports remain disabled to preserve LFS DirectInput reading.

If the active controller disconnects during a solo race, reconnect and confirm to resume. An online race continues. During a replay, A pauses or plays, LT/RT seek five seconds backward/forward, and B or Start opens the replay menu.

## Vibration and telemetry HUD

In **DRIVING → Driving vibration**, adjust strength with left/right or the slider and test with X (or **Test vibration** on the right); values save immediately. The default is 50%. Set it to 0% to turn it off. The test result appears in the right-hand status area. With several gamepads in **Auto**, vibration follows the one sending steering or pedal input. Choose a fixed source on the **Controller** row if needed. XInput and SDL gamepad vibration are supported. A single unmapped DirectInput gamepad can receive driving vibration when its driver supports force feedback. For PlayStation, use USB for vibration. Engine speed, gear shifts, sliding and impacts drive the vibration. OutSim adds wheel and suspension detail when available (Setup enables `OutSim Mode 2` in `cfg.txt` automatically when `OutSim Mode 0` is present).

Enable **Telemetry HUD** under **Options → Display** to display an on-track RPM shift-light strip, gear (`R/N/1..7`), steering assist limit/correction bar, front lockup slip indicator, and `PIT` / `ABS` badges.

## Steering assist and curves

In **DRIVING → Steering assist**, choose **Balanced**, **Strong**, **Drift**, or **Off**. The default **Balanced** setting keeps full lock for parking and reversing. Small stick movements stay precise at speed. Large movements are softened further when the front tyres begin to scrub. **Strong** adds more assistance, and **Drift** widens countersteer support for sustained slides.

LfsPad compares stick movement in both directions with the steering angle reported by LFS. When the angle is unavailable, it learns from steady corners. Countersteer fades as the slide settles. A deliberate correction into the slide opens up the steering range so you can catch it yourself.

**Steering curve** is a separate setting in the same section. **Soft** and **Extra soft** reduce small movements around the middle of the left stick. You can use both settings together while driving with one connected gamepad using the left stick's horizontal axis for steering.

## Multiple controllers

If several controllers are connected, use the **Controller** row in settings to choose the input source. Separate synthetic sliders require a single active controller matched to the game's DirectInput device.
