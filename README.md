# DIsland

<img src="assets/disland-logo.png" alt="DIsland mountain and sun logo" width="112">

A native Windows desktop shell with a compact island, a floating panel, desktop widgets, and a wallpaper gallery.

## Preview

https://github.com/user-attachments/assets/136626cc-7f8f-4abb-98af-99a07d3c8e94

## What’s new in 0.12.0

- **Navigation and Panel Only:** **Right-click** the collapsed bar for the panel picker. In Panel Only, tap either **Ctrl** to open Dashboard and tap again to collapse it. **Middle-click** the collapsed notch (or **Ctrl+Alt+Space** with a panel open) hides Disland. Centered floating panels now default to off. **Reset panel** restores the current settings group, one widget, or all widgets.
- **Appearance:** new **Colorized** (saved per style), **Reduce dominant tone** and **Custom** color mode with panel, card, accent and text pickers.
- **Wallpaper transitions:** ten effects plus Off and Random, with duration, easing, origin, geometry and round-trip preview. **Ctrl+Alt+Shift+W** shuffles wallpapers; an optional interval shuffles automatically. **Ctrl+Alt+W** opens the gallery.
- **Widgets:** widgets default to transparent. Clock presets are **Classic, Split date, Anurati, Amanojaku, Onsen Japan** and **Brush date**; DIsland offers a private font download on first launch if they are missing. Visualizer styles are **String, Bars, Audio spectrum** and **Multi String**, with Line rotation, Circle mode, fade-out when playback stops, and lyric text shadow strength.
- **Music and Dashboard:** online lyric lookup is on by default. Fullscreen Words shows an instrumental blob and a track card during gaps or pauses. The Dashboard calendar always shows the current week.
- **Not in this update:** the optional custom taskbar / custom Start from the earlier desktop-shell branch is not part of this source tree. Windows' native taskbar stays in use.

## Download
| Application | Platform | Download |
| ---| --- | --- |
| <img src="assets/disland-logo.png" alt="DIsland mountain and sun logo" width="56"> | Windows | [Download](https://github.com/darkmoppen/DIsland/releases/download/v0.12.0/DIsland.exe)

### Notes about the newer features

- **Display fonts are not bundled.** Day Clock offers a private download of the optional display fonts; the demo fonts are for personal use only and are not redistributed. Choose Later to keep fallback fonts, or retry under **Settings → Updates → Optional components**.
- **Volume gain is conditional.** Positive gain up to 200% is offered only when the default output device advertises a supported dB range.
- **Audit status.** The 25 December audit logged 8 failed UI-runner scenarios and some manual-only areas (real Win+D/fullscreen, multi-monitor, tray and notification integration). Build outputs are unsigned and have no installer; verify those areas on your own Windows desktop.
- **Optional components and permissions.** FFmpeg, Frame Rust, Lively and display fonts are downloaded only after approval and SHA-256 verification. DIsland writes user data under `%LOCALAPPDATA%\DIsland`.

## Use

- Click the collapsed bar to open the panel. **Right-click** it for the panel picker. Open the separate Settings window from the picker or the Dashboard gear. Press **Esc** to close Settings or collapse the active panel.
- **Settings → Layout → Panel only** opens Dashboard on edge hover. Tap either **Ctrl** to open Dashboard, or tap it again to collapse an expanded panel or picker. **Middle-click** the collapsed notch, or press **Ctrl+Alt+Space** with a panel open, to hide Disland. Use the shortcut again to restore it.
- Use **Left/Right** to switch panels, **Up/Down** to move focus, and **Enter** to activate a control. **Space** plays or pauses when Music is focused.
- Press **Ctrl+Alt+K** for Quick Actions. Change the shortcut in **Settings → Shortcuts**.
- **Settings → Appearance** saves your style and color mode separately. The Appearance tile in Controls also offers both settings.
- **Alt+Enter** opens a floating calculator in the foreground app’s monitor. Try `5 ft in inches`, `1h 30min to minutes`, `18% of 1250` or `sqrt(pow(3,2)+pow(4,2))`. Press **F1** or click the information icon for examples. **Esc** dismisses help first. Enter copies the result and saves it as `ans`. Up and Down recall the last 24 committed expressions during this session. Esc returns to the previous window. Disable the global shortcut in **Settings → Shortcuts** if another app needs it. Quick Actions also has **Floating calculator**.
- **Settings → Layout → Centered floating panels** defaults off. Turn it on to center expanded panels.
- **Settings → Updates** shows the installed version and checks for a newer tagged release. Release builds also check daily. Choose **Update and restart** to install, or **Later** to keep working. See [publishing and configuring updates](docs/UPDATES.md).
- Clipboard history is opt-in and stays in memory. **Include images and files** is a separate switch. Drop files on Shelf to keep them for the session without moving them.
- Create reusable text in **Apps → Saved snippets**. Quick Actions searches snippet names.
- **Keep Awake** in Controls temporarily prevents idle sleep. Right-click for 15, 30, 60 or 120 minutes, or until disabled. The default is 60 minutes. Display wake and automatic wake while recording start enabled. Disable on battery is optional. Normal power behavior returns on exit.
- **Alt+N** opens Scratchpad. Press **Esc** to hide it, **Ctrl+N** for a new note, **Ctrl+F** to search all notes and **Ctrl+P** to pin it. The editor saves plain Markdown locally in %LOCALAPPDATA%\DIsland\Notes. Press **Ctrl+Shift+C** to copy, **Ctrl+S** to export, **Ctrl+L** to toggle a checklist line, **Ctrl+T** to send lines to To-do or **Ctrl+=** to calculate the selection or current line. Disable the hotkey under Shortcuts. Notes remain unencrypted on this Windows account.
- **Record** checks for FFmpeg in your configured location, DIsland's managed folder and PATH. If it is missing, choose Yes to download the verified Windows build and continue to recording. No cancels this attempt. The next Record action asks again if FFmpeg is still missing. Choose a custom executable or output folder in **Controls → Recorder setup**.
- **Settings → Updates → Optional components** lets you install an optional component ahead of time, locate its folder or check detection again. Installing FFmpeg there never starts a recording. The embedded Windows PowerShell helper downloads only after approval and compares each package with its pinned SHA-256 digest before use. Managed files stay in %LOCALAPPDATA%\DIsland\Dependencies. Setup leaves system PATH unchanged.
- Use **Reset panel** to restore the current settings group. The Widgets overview resets every widget; inside an individual widget the reset applies to that widget.

## Appearance

**Colorized** increases panel and card saturation and remembers your choice per style. **Reduce dominant tone** uses secondary wallpaper colors for cards, highlights and selected controls. **Custom** lets you set panel, card, accent and text colors directly.

Choose **Default**, **Neumorphism**, **Neobrutalism**, **Bento grid** or **Glass**. The swatches show the sampled wallpaper color followed by the panel, card, accent and text colors. Every style supports all color modes, including Custom.

| Color mode | What determines light or dark |
| --- | --- |
| Light | Always light |
| Dark | Always dark |
| System default | The Windows app theme |
| Wallpaper default | Brightness, saturation and the proportion of bright pixels across the wallpaper |
| Custom | Explicit panel, card, accent and text colors you pick |

The wallpaper-based modes use the wallpaper hue; Custom uses the colors you choose. The picker groups related shades so a small saturated object has less influence than a large background. A light blue sky can yield a pale blue panel with dark navy text. A dark ocean can yield a deep blue panel with light text. Glass blurs the wallpaper behind the dock.

New installations use Wallpaper default. Upgrading preserves an old Light or Dark selection as a fixed mode on the Default style. Select Wallpaper default once for automatic tone changes. If Windows cannot provide a readable wallpaper, DIsland uses the desktop background color. Lively videos use the underlying Windows background.

## Music and lyrics

Scroll anywhere on the compact island to cycle in either direction. The greeting/time remains available during music. Lyrics and Spectrum each have a stop, as do active timers, recording, and charging. **Lyrics** pairs the cover and a scrolling lyric with a tiny spectrum. In **Spectrum**, the waveform height follows audio and its colour shows playback position. Click or drag it to seek.

Hover on a music island for one second to open the mini-player. Use its transport controls, select **Lyrics** for Karaoke, or click the cover for full Music. Moving away dismisses the mini-player. In full Music, lyrics sit above the progress bar and playback controls. Scroll the lyrics to browse, click a line to seek, or stop scrolling for three seconds to follow playback again.

Double-click the lyrics viewport to enter **Karaoke Mode**. Five lines surround the current lyric. Karaoke stays open when the pointer leaves; press **Esc** to return. Enhanced `.lrc` files with `<mm:ss.xx>` word timestamps enable word highlighting. Karaoke follows whole lines for standard LRC. Online lyric lookup defaults on and respects saved choices.

**F11** opens fullscreen playback. Words shows a blob during instrumental gaps and a small track card during gaps and pauses. **Tab** cycles through Words, Clock, Lyrics and CD. **Space** toggles playback. **Left / Right** seek five seconds. **Esc** returns to Music. Starting from Karaoke opens Lyrics directly. Move the pointer to reveal the controls, then drag the timeline to preview the elapsed and remaining times. In CD mode, drag clockwise from twelve on the outer rim to seek or click the centre to pause. The disc turns with playback and stops when paused.

In **Settings → Karaoke**, choose the starting layout, idle timeout, backdrop, track details, text size, surrounding lines, clock format and CD rotation. Choose an edge tint and glow strength. The spectrum can appear on both sides, along the bottom or on all four edges. Reduced motion disables the spinning artwork and reactive edge animation.

**Settings → Music Player → Music apps only** skips recognized web browsers and video sessions. It prefers playing music sessions and accepts a known music app if Windows omits its media type. While filtering, visualizers use process loopback for the matched player. They stay quiet when Windows cannot isolate a single matching app on the default output. The separate screen recorder's system audio option is unchanged. Leave this switch off to use the Windows current session and default output mix.

Shuffle and repeat try Windows media commands even if the app omitted the corresponding availability flag. If a command is rejected, DIsland looks for a single visible, enabled English button in supported players. Open the player queue if needed. Some players expose neither a command nor an accessible control.

**Settings → Music Player** groups the controls under Compact Island, Spectrum Visualizer, Lyrics Appearance, Lyrics Animations, Instrumental Sections, and Appearance & Performance. Choose from Material Kinetic, Liquid Karaoke, Ambient Cinema, Poetic Editorial, Neon Echo, Retro Terminal, and Floating Capsules. Each preset chooses its typography and uses an installed fallback when its preferred fonts are absent. You can adjust motion, inactive-line opacity and softness, select reduced motion, or reset the presentation defaults.

## Shelf and Clipboard

Open **Shelf** to stage files and folders for the current session. Drop multiple items from Explorer together; the newly added batch is selected automatically. Shelf retains references rather than moving or deleting the originals (up to 64 items).

- Shelf shows dropped files and Clipboard items together. Search both sources or use the All, Text, Links, Images, Files, Colors and Code filters.
- Click to select, Ctrl-click to toggle, Shift-click to select a range, or drag a selection rectangle from a checkbox or empty grid space. Ctrl-drag adds to the current selection. **Select all** or Ctrl+A selects the matching files from the active source.
- Drag any selected file to send the entire selection in one native Windows file-drop operation. Dragging an unselected item sends that item alone. The drop target must accept files. Successful file-copy drops collapse the panel; canceled drops preserve the selection.
- Use Copy (Ctrl+C), Remove (Delete), and Undo for the active file section. Remove and Clear Shelf remove references only; Undo restores the last removal. Double-click or Open launches the file; Reveal opens its location in Explorer.
- Use the **Shelf files / Clipboard files** menu to switch the toolbar’s active source and configure Clipboard history. Text, links and Clipboard images can be copied or dragged individually. Clipboard history and Shelf are session-only.

## Dashboard and Apps

Dashboard combines the profile greeting and nine widgets. The default grid puts Clock, Weather and System Activity on the left, Calendar, Timers, Music and Quick Access in the middle, and Tasks and the recorder on the right. Smaller panels, weather editing and customized widget arrangements use a scrollable layout. Click the avatar for profile options or the ellipsis for Quick Actions.

- **More** opens System information. Switch between **Neofetch** and **Graphical** directly in that view.
- The recorder card shows the mode, elapsed time, saving state, and recent recordings from the configured folder and Videos\DIsland. Each row offers icon buttons to play the file, reveal it in Explorer, or move it to the Recycle Bin after confirmation. Tasks share their checked state with the desktop To-do widget. Right-click a task to remove it.
- **Power** morphs the dashboard into a compact four-action panel: Lock, Sleep, Restart and Shut down. Restart and shutdown require confirmation. Back or Esc restores the dashboard.
- The timer widget has an always-visible **Flip** control to cycle Focus, Countdown and Stopwatch, even when none are running. Flipping the visible timer does not change any clock's state. Full timer setup remains available through the timer activity and Quick Actions.
- The Dashboard calendar always shows this week. Click the weather pencil to edit the city, or the album artwork to open Music. Right-click Dashboard to move, hide, replace or restore widgets. The default arrangement includes an audio-reactive music progress indicator and compact transport buttons.

Shared native controls use theme-derived surface, primary and text colours with Caelestia-inspired rounded and animated hover/press geometry. The [design reference](docs/CAELESTIA-DESIGN-REFERENCE.md) describes the upstream behavior; no upstream QML or assets are copied.

## Wallpaper transitions

Click the transition name to cycle or right-click to select an effect. Effects are **Off**, **Circular Reveal**, **Sea Wave Wash**, **Circle Enclosing**, **Tilted Sliders**, **Random**, **Fade**, **Directional Wipe**, **Angled Wipe**, **Ripple** and **Pixel Dissolve**. Wallpaper settings include duration, easing, origin, monitor geometry (independent per monitor or synchronized) and a round-trip preview of the selected still.

**Shuffle** applies a still from the current folder; **Ctrl+Alt+Shift+W** also shuffles. Set the shuffle interval in minutes to schedule changes (zero disables it). **Ctrl+Alt+W** opens the gallery. If the desktop cannot host an animation safely, Windows applies the image directly.

## Video wallpaper

Choose **Frame Rust** or **Lively** under a video or in **Settings → Wallpaper**. Apply asks on first use if you have no previous player. You can decline installation and try again later. An existing Lively selection remains available. Switching away from a DIsland-controlled Lively wallpaper asks before stopping playback on all monitors.

**Frame Rust** uses the portable [3.3.0 Windows release](https://github.com/aliumutidiz/frame-rust/releases/tag/v3.3.0) with its video worker and libmpv. DIsland starts the worker without a tray icon, passes the original video path and remembers it for relaunch. Audio starts muted. Pause releases the worker. Restart and mute changes replay from the beginning. Stopping or applying a still image clears automatic replay. You can also locate frame-rust.exe or bin\frame-tools.exe from a complete installation.

**Lively** uses the [2.2.1.0 desktop installer](https://github.com/lively-community/lively/releases/tag/v2.2.1.0). Finish the installer and any first-run prompts. For existing installations, connect Lively in Wallpaper settings if needed. Choose the library folder there if automatic detection misses a custom location. Apply a video once and finish any import prompt in Lively. DIsland checks the saved project and the library before sending a raw video again. It stores the normalized source path and project folder in settings. Identical filenames in different folders require matching contents. If a previously requested project is missing, use Retry only after checking the library. Existing duplicates are left untouched.

With Lively selected, use **Pause**, **Mute / Unmute** and **Stop video** under the thumbnail. The same audio toggle is in **Settings → Wallpaper**. It controls all Lively wallpapers together. DIsland restores the last known nonzero wallpaper volume, using 50% if no previous level is available. Changing sound leaves the selected project and system volume alone.

## Desktop widgets

Visualizer supports **String**, **Bars**, **Audio spectrum** and **Multi String**. **Line** rotates through 360 degrees. **Circle** remembers its own radius and suspends full-edge placement. The visualizer fades when playback stops and stays visible while editing.

- In **Settings → Widgets → Clock**, choose from **Classic**, **Split date**, **Anurati**, **Amanojaku**, **Onsen Japan** and **Brush date**. Split date is a transparent clock with large digits, a raised AM/PM indicator and a stacked date, starting at the upper right. Each face remembers its own position, size, time format and date visibility.
- If display fonts are missing, DIsland offers a private download on first launch. Choose **Later** to keep fallback fonts, or retry under **Settings → Updates → Optional components**. Demo fonts are for personal use only and are not bundled.
- On **Brush date**, click the play or headphones symbol to open Music.
- In **Settings → Widgets → Visualizer**, enable **Use full desktop edge** and select Bottom, Top, Left or Right. The widget follows the current monitor’s work area, leaving the Windows taskbar clear. Disable it to restore the floating placement. To use a different monitor, move the floating widget there first.
- For the video layout select **Audio spectrum → Use full desktop edge → Bottom**, then enable **Show lyrics → Center** with previous and next lines. **Size and position → Depth** adjusts how far the visualizer reaches into the desktop. Bars and Audio spectrum share the same thickness and spacing. The side orientations keep text upright.

- In **Settings → Widgets → Visualizer**, turn on **Show lyrics**, then choose **Top**, **Center** or **Bottom**. Top and Bottom share controls for alignment, neighboring lines, size, edge spacing, background opacity and text shadow strength. Center has its own text size and neighboring lines. The two sides use the same bar positions, widths and heights in every mode. Full-edge Audio spectrum continues behind centered lyrics.
- Load a synchronized .lrc or enable online lyrics. Scroll to browse, click a timed line to seek, or wait three seconds to follow playback again. Plain lyrics stay where you scroll and cannot seek. If no lyrics are available the widget shows the title, or a waiting message when no track is active.
- Widgets default to transparent. Drag the lower-right corner to resize an unlocked widget. Day Clock settings include a font preview and spacing adjustment.
- Scroll the timer digits to adjust the selected unit, or click the digits to enter a duration as minutes or minutes and seconds. The desktop timer's **Flip** button cycles Focus, Countdown and Stopwatch.
- **Ctrl+Alt+K** opens Quick Actions. Use **Controls → Notifications** for alerts and Windows quick settings.
- Controls includes alarms, a screen color picker, Windows Game Mode, and a performance review for minimized apps. Confirming the review sends a normal close request so applications can prompt you to save. Positive volume gain is available only if the default audio output advertises a supported dB range. Shuffle and repeat depend on the active media app.

The default **Apps** grid includes File Explorer and Windows Calculator. Saved pin choices take priority. Choose an empty tile to pin an action or application. Use the small menu on an occupied tile to change or remove it. Pins are also available in Quick Actions. For Music artwork effects, choose **one GIF** to keep it across tracks or **a GIF folder** to shuffle once per song.

## Audit

See the [25 December audit review](docs/AUDIT-2026-12-25.md) for the findings, test limits and Windows rerun instructions. The audit found 8 failed UI scenarios in its runner; these were audit-runner failures, not proof of 8 broken features, and need rerunning with the included scenarios. This update is in `0.12.0` (see `VERSION`); Windows on-device checks for real Win+D/fullscreen, multi-monitor, tray, notifications and hotkeys remain manual.

For the full design checklist and known gaps, see [docs/QA.md](docs/QA.md) and [docs/REFERENCES.md](docs/REFERENCES.md).

## Project layout

| Path | Contents |
| --- | --- |
| `src/` | Win32 application, rendering, and portable helpers |
| `assets/` | Original logo PNG, Windows icon, and its size generator |
| `tests/` | Portable tests, native Windows tests, and the isolated UI smoke test |
| `tools/ui-audit/` | Windows screenshot audit and fixture scenarios for the Dashboard, visualizer and other panels |
| `docs/` | [QA checklist](docs/QA.md) and [design references](docs/REFERENCES.md) |

DIsland writes personal settings and snippets under `%LOCALAPPDATA%\DIsland`. Keep that folder, recordings, and build outputs out of Git. See the [design references](docs/REFERENCES.md) for provenance.

## Build

Use Windows 10 or 11, Visual Studio 2022 Build Tools with **Desktop development with C++**, an x64 toolchain, and a Windows SDK with C++/WinRT.

From the project folder in PowerShell:

```powershell
.\build.cmd /nopause
```

The build runs the core and native Windows tests, then writes `dist\DIsland.exe`. Keep the executable in a permanent folder. A newly launched copy requests an orderly handoff from an existing copy of the same or an older version. DIsland waits for recording finalization and retargets its own enabled Windows Startup shortcut. A disabled or unrelated shortcut stays untouched. The x64 source can also be built from `CMakeLists.txt`.

