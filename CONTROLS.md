# LfsPad controller guide

[Home](README.en.md) · [Türkçe](KONTROLLER.md) · **English**

The **Controller icons** setting shows or hides the routine corner prompts. Binding, shortcut and confirmation prompts still use plain text when icons are off.

## Menus and text entry

| Action | Default control |
|---|---|
| Move between items | D-pad or left stick |
| Select / go back | A / B |
| Change tabs or turn a page | LB / RB (tabs & lists) · LT / RT for fast list paging |
| Adjust sliders faster | Left / Right (accelerates when held) · LT / RT for fast steps |
| Open the race menu | Start |
| Open LfsPad settings | Hold LT and RT together in a menu |
| Switch to the pointer | Move the right stick (auto-cursor; D-pad/left stick returns to focus) or click R3 to lock/toggle. Hovering over a button softens speed. Click with A, right-click with X, hold A to drag, scroll with D-pad or LT/RT. |
| Switch to keyboard / mouse | Moving the mouse or typing automatically hides the gamepad menu overlay without affecting driving; touching the controller resumes focus on the hovered item. |
| Type | Y opens the keyboard or changes case. X deletes a character. Start submits the text. |

On PlayStation, use Cross, Circle, Square and Triangle for A, B, X and Y. L1/R1 are the shoulder buttons and L2/R2 are the triggers. Use Options for Start and Share or Create for Back. Sixaxis and DualShock 3 use Start and Select.

Open **Options → LfsPad**, or hold both triggers in a menu. Left/middle rows cover **GENERAL**, **DRIVING**, and **SHORTCUTS & VERSION** (including native sliders); **LB/RB** switches between that column and the right **SETTINGS** action column. In **GENERAL → Language**, press left/right or A to switch between Turkish and English, then choose **Save** (or press **B** to discard).

The on-screen keyboard opens automatically whenever you focus an LFS text field with the gamepad — standard dialogs (driver name, plate, setup/replay rename, unlock, server join/host), in-game chat (`T`), **Search / Author** in Mods, and **Search** in Multiplayer Servers (automatically docking above bottom-edge fields). **Done** (or **Start**) submits the text and **B** closes the editor. You can also click the keys with the mouse, and LFS handles password masking natively.

Use left/right or A in **GENERAL → Player profile** to choose from three profiles. The first time you select a profile, it copies your current LfsPad controller settings. Button bindings, stick deadzone, cursor speed, vibration, icons and menu shortcuts are stored per profile. Press **X** (or **Rename profile** on the right) to rename with the on-screen keyboard, **Start** to accept the name, then **Save** to keep it. **B** on the main settings screen discards unsaved changes. Manage driving bindings in LFS's own **Options → Controls** menu.

## Shortcuts

Hold Back, press a direction, then release Back and press A to open the highlighted item.

| Screen | Up | Down | Left | Right |
|---|---|---|---|---|
| Main menu | Single player | Options | Replays | Multiplayer |
| Single-player setup | Garage | Go | Track | Driver |
| Garage | Setups | OK | Colours | Viewer |
| Options | Controls | OK | Display | Graphics |
| Pause menu | Resume | Pit | Options | Show replay |

In the right column, open **Menu shortcuts**, move up/down to pick a row and left/right to change its target. Assigning a target already in use swaps the two directions. Choose **Off** to clear one, or press X to restore defaults for that screen. Press A to apply, then **Save** on settings to keep changes. Unavailable targets are dimmed.

Assign **Axes / FF** to any direction in the main or pause menu to go straight to the pedal axes settings. In the garage, assign **Skin list** to open the list from any tab. LFS requires an editable colour for skin selection. Pick the direction and press A to open the favorite.

To use the buttons one at a time, save **Tap then choose** under **SHORTCUTS & VERSION → Shortcut input**. Tap and release Back, choose a direction, then press A. Tap Back again or press B to dismiss the panel. If Back is bound to the D-pad, use the left stick to reach all four directions.

To change a button, open **Button bindings** in the right column, highlight its action, press A or X (or click **Assign**), release all buttons and press the new button. You can also cycle buttons with left/right or the `<`/`>` arrows, reset with **Reset defaults**, and return with **Back** (or **B**). Use the left stick to navigate when a D-pad direction is assigned to an action. Choose **Save** to keep changes or **Cancel** / **B** on the main screen to discard.

For driving bindings, open the game's **Options → Controls → Buttons 1 / 2**. Select the controller binding for the action, release the button that opened it, then press a D-pad direction.

## Garage and lists

Change tabs with LB/RB. Pick a setup, colour or skin with up/down, then press A. Hold a direction at the edge to scroll the selected list. On a colour slider, press A, adjust with left/right, then press A or B to leave the slider. In the viewer, rotate the car with the right stick, zoom out with LT or in with RT, and return to the garage with B. After switching windows or reconnecting, release the stick and triggers before continuing.

In replay, server and mod lists, hold up/down to scroll faster or use LB/RB to turn a page.

For RFS, open LFS Options and press **LB + RB** together. Move the pointer to the **RFS** tab with the right stick and press **A** to open it. Hold A to drag or use D-pad up/down to scroll. Press **B** to leave pointer mode.

## On track

While driving **on track**, you have three fast ways to trigger LFS keyboard shortcuts:

- **Direct D-pad (signals & headlights):** By default on track, `←` toggles the Left indicator (`7`), `→` Right indicator (`8`), `↓` Hazard lights (`9`), and `↑` Headlights low/off (`3`).
- **Quick-button + D-pad chord:** Hold `Back` (or your configured Quick actions button) + `↑` to cycle headlights, `↓` low/high beam, `←` front fog lights, and `→` rear fog light.
- **4-category sticky Quick Hub (`Back` + `LB/RB`):** Hold `Back` (0.28 s) and tilt the right stick for **Camera (`↑`)**, **Mirrors (`←`)**, or **Pit info (`→`)** on release — or press **LB/RB** to switch to **Lights**, **View**, **Race**, or **Messages (`F1`–`F8`)**. Switching to any list tab locks the panel open so you can release `Back` and select with **D-pad + A** (**B** or **Back** closes).
- **50 commands, live dots & `2x` guard:** Includes Headlight flash (`head_flash`), Pit speed limiter (`/press l`), Ignition (`/press i`), Reset car (`/press space`), and `F1`–`F8` quick messages. Indicators/hazards toggle OFF automatically on repeat presses, live green dots reflect active `IS_AII ShowLights` status, and race-ending commands (`enter_pits`, `spectate`, `reset_car`, `vote_restart`, `watch_replay`) require a `2x` repeat press within 2 seconds.

In settings, **DRIVING → Driving shortcuts** switches between **D-pad + chord**, **Chord only** (recommended if you bound D-pad natively in LFS), and **Off**, while **Driving shortcuts** on the right remaps all 8 slots (**X** jumps categories cleanly).

### Pedals, Soft-ABS & hardware haptics
Open **Pedals & haptics** from the main right column (or apply **Road / GT**, **Formula**, **Drift**, or **Raw** presets in one click) to configure independent **Throttle/Brake curves** (`Linear / Soft / Progressive`), **Trigger deadzone** (`0–15%`), optional **Soft-ABS lockup assist** (requires **Split pedals** enabled), **Trigger haptics** (USB DualSense adaptive triggers and Xbox Impulse Triggers via `Windows.Gaming.Input`), **RGB shift/pit/ABS LED**, and optional **Gyro steering** (`L3` recenters, or `R3` if Quick actions uses `L3`). DualSense/DS4 adaptive triggers, LED, and gyro require USB because enhanced Bluetooth reports remain disabled to preserve LFS DirectInput reading.

If the active controller disconnects during a solo race, reconnect and confirm to resume. An online race continues. During a replay, A pauses or plays, LT/RT seek five seconds backward/forward, and B or Start opens the replay menu.

## Vibration and input display

Open **Test controller** in the right column of **LT + RT** settings to check each D-pad direction and both triggers one at a time. Both trigger readings are shown live. Press A for a short pulse at each vibration step, then use A if you felt it or X if you didn't. A failed vibration command appears as a separate result. Use X to skip a step or B to go back to settings.

In **DRIVING → Driving vibration**, adjust strength with left/right or the slider, test with X (or **Test vibration** on the right) and save with **Save**. The default is 50%. Set it to 0% to turn it off. On the F710, enable vibration on the controller itself. The test result appears in the right-hand status area. With several gamepads in **Auto**, vibration follows the one sending steering or pedal input. Choose a fixed source on the **Controller** row if needed. XInput and SDL gamepad vibration are supported. A single unmapped DirectInput gamepad can receive driving vibration when its driver supports force feedback. For PlayStation, use USB for vibration. Engine speed, gear shifts, sliding and impacts drive the vibration. OutSim adds wheel and suspension detail when available.

Enable **Live input display** to compare your controller input in the lower-left corner with what LFS receives in the lower-right corner. Both displays have transparent backgrounds. An amber outline marks a filtered button. If LFS doesn't show separate pedals, follow the axis setup in the [installation guide](README.en.md#quick-install).

## Steering and clutch

In **DRIVING → Steering assist**, choose **Balanced**, **Strong**, or **Off**, then choose **Save**. The default **Balanced** setting keeps full lock for parking and reversing. Small stick movements stay precise at speed. Large movements are softened further when the front tyres begin to scrub. **Strong** adds more assistance.

LfsPad compares stick movement in both directions with the steering angle reported by LFS. When the angle is unavailable, it learns from steady corners. Countersteer fades as the slide settles. A deliberate correction into the slide opens up the steering range so you can catch it yourself.

**Steering curve** is a separate setting in the same section. **Soft** and **Extra soft** reduce small movements around the middle of the left stick. You can use both settings together, and both are saved in your player profile. They apply while driving with one connected gamepad using the left stick's horizontal axis for steering.

From the pause menu, hold LT and RT and select **Auto clutch** in the right column. Press A to focus LFS's own switch in **Options → Driver**, then press A to turn it on or off. In sequential mode, you still choose gears yourself. LFS shows this switch when the car and gearbox support it.

## Older controllers

With Sony's `sixaxis.sys` driver, set `PlayStation3SonyDriver=1` under `[Input]` in `LfsPad.ini` and restart LFS. If several controllers are connected, use the Controller row in settings to choose the input source. Separate synthetic sliders require a single active controller matched to the game's DirectInput device.
