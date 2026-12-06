# DIsland

<img src="assets/disland-logo.png" alt="DIsland mountain and sun logo" width="112">

A native Windows desktop shell with a compact island, a floating panel, desktop widgets, and a wallpaper gallery.

## Preview
https://github.com/user-attachments/assets/483c0dc8-3a89-4d9a-a68c-4a1f25444ab9

## Build

Use Windows 10 or 11, Visual Studio 2022 Build Tools with **Desktop development with C++**, an x64 toolchain, and a Windows SDK with C++/WinRT.

From the project folder in PowerShell:

```powershell
.\build.cmd /nopause
```

The build runs the core and native Windows tests, then writes `dist\DIsland.exe`. Exit any running DIsland before launching the new executable. The x64 source can also be built from `CMakeLists.txt`.

## Use

- Click the collapsed bar to open the panel. Middle-click it for a two-row picker: Dashboard, Music, Controls, Shelf, Apps, Wallpaper, Widgets, and Settings. The picker follows your favorite-panel order. Press **Esc** to return to the bar.
- Use **Left/Right** to switch panels, **Up/Down** to move focus, and **Enter** to activate a control. **Space** plays or pauses when Music is focused.
- Press **Ctrl+Alt+K** for Quick Actions. Change the shortcut in **Settings → Shortcuts**.
- **Settings → Appearance** offers **Dark, Light, and Glass**. Light retains the translucent white finish previously called Clear. Earlier Tinted settings open as Dark; the earlier opaque Light opens as the new Light. Glass uses wallpaper blur.
- **Settings → Layout → Centered floating panels** is on by default. Turn it off to open expanded panels at the configured edge.
- **Settings → Updates** shows the installed version and checks for a newer tagged release. Release builds also check daily. Choose **Update and restart** to install, or **Later** to keep working. See [publishing and configuring updates](docs/UPDATES.md).
- Clipboard history is opt-in and stays in memory. **Include images and files** is a separate switch. Drop files on Shelf to keep them for the session without moving them.
- Create reusable text in **Apps → Saved snippets**. Quick Actions searches snippet names.
- Choose FFmpeg and an output folder in **Controls → Recorder setup**.

## Music and lyrics

Scroll anywhere on the compact island to cycle in either direction. The greeting/time remains available during music. Lyrics and Spectrum each have a stop, as do active timers, recording, and charging. **Lyrics** pairs the cover and a scrolling lyric with a tiny spectrum. In **Spectrum**, the waveform height follows audio and its colour shows playback position. Click or drag it to seek.

Hover on a music island for one second to open the mini-player. Use its transport controls, select **Lyrics** for Karaoke, or click the cover for full Music. Moving away dismisses the mini-player. In full Music, lyrics sit above the progress bar and playback controls. Scroll the lyrics to browse, click a line to seek, or stop scrolling for three seconds to follow playback again.

Double-click the lyrics viewport to enter **Karaoke Mode**. Five lines surround the current lyric. Karaoke stays open when the pointer leaves; press **Esc** to return. Enhanced `.lrc` files with `<mm:ss.xx>` word timestamps enable word highlighting. Standard timed lyrics follow the line, without inventing word timings. Online lyric lookup remains opt-in.

**Settings → Music Player** groups the controls under Compact Island, Spectrum Visualizer, Lyrics Appearance, Lyrics Animations, Instrumental Sections, and Appearance & Performance. Choose from Material Kinetic, Liquid Karaoke, Ambient Cinema, Poetic Editorial, Neon Echo, Retro Terminal, and Floating Capsules. Each preset chooses its typography and uses an installed fallback when its preferred fonts are absent. You can adjust motion, inactive-line opacity and softness, select reduced motion, or reset the presentation defaults.

## Shelf and Clipboard

Open **Shelf** to stage files and folders for the current session. Drop multiple items from Explorer together; the newly added batch is selected automatically. Shelf retains references rather than moving or deleting the originals (up to 64 items).

- Files are grouped into collapsible Folders, Images, Video, Audio, Documents and Other sections with item counts. Rows show the filename and parent location.
- Click to select, Ctrl-click to toggle, Shift-click to select a range, or drag a selection rectangle from the checkboxes or empty list space. Ctrl-drag adds to the current selection. Use **All** or Ctrl+A to select every matching file across groups, including collapsed groups. Each group also has a Select/Deselect control.
- Drag any selected file to send the entire selection in one native Windows file-drop operation. Dragging an unselected item sends that item alone. The drop target must accept files. Successful file-copy drops collapse the panel; canceled drops preserve the selection.
- Use Copy (Ctrl+C), Remove (Delete), and Undo for the active file section. Remove and Clear Shelf remove references only; Undo restores the last removal. Double-click or Open launches the file; Reveal opens its location in Explorer.
- Scroll to **Clipboard** for its separate history. Its file rows support the same selection and batch file-drag controls. Text, links and clipboard images retain individual native copy/drag behavior: arbitrary mixed clipboard data is not exported as a single file batch. Clipboard history and Shelf are session-only.

## Dashboard and Apps

Dashboard combines the profile greeting and six daily widgets. At the normal panel size, the default arrangement fits Clock and Weather on the left, Calendar, Timers and Music in the middle, and Tasks on the right. Smaller panels, month view, weather editing and customized widget arrangements use a scrollable layout. Click the avatar to edit the profile or accent, and the ellipsis to open Quick Actions.

- **System** morphs the dashboard into a standalone information panel without the dashboard header or navigation. In **Settings → Layout → Dashboard**, choose **Neofetch** (default: avatar, monospaced specifications and colour swatches) or **Graphical** (live CPU history, RAM ring, storage bars and device information). Back or Esc restores the dashboard.
- **Power** morphs the dashboard into a compact four-action panel: Lock, Sleep, Restart and Shut down. Restart and shutdown require confirmation. Back or Esc restores the dashboard.
- The timer widget has an always-visible **Flip** control to cycle Focus, Countdown and Stopwatch, even when none are running. Flipping the visible timer does not change any clock's state. Full timer setup remains available through the timer activity and Quick Actions.
- Click the calendar to browse months, the weather pencil to edit the city, or the album artwork to open Music. Right-click Dashboard to move, hide, replace or restore widgets. The default arrangement includes an audio-reactive music progress indicator and compact transport buttons.

Shared native controls use theme-derived surface, primary and text colours with Caelestia-inspired rounded and animated hover/press geometry. The [design reference](docs/CAELESTIA-DESIGN-REFERENCE.md) describes the upstream behavior; no upstream QML or assets are copied.

In **Apps**, choose an empty tile to pin an action or application. Use the small menu on an occupied tile to change or remove it. Pins are also available in Quick Actions. For Music artwork effects, choose **one GIF** to keep it across tracks or **a GIF folder** to shuffle once per song.

## Download
| Application | Platform | Download |
| ---| --- | --- |
| <img src="assets/disland-logo.png" alt="DIsland mountain and sun logo" width="56"> | Windows | [Download](https://github.com/darkmoppen003-ai/DIsland/releases/download/v0.10.0/DIsland.exe) |
## Project layout

| Path | Contents |
| --- | --- |
| `src/` | Win32 application, rendering, and portable helpers |
| `assets/` | Original logo PNG, Windows icon, and its size generator |
| `tests/` | Portable tests, native Windows tests, and the isolated UI smoke test |
| `docs/` | [QA checklist](docs/QA.md) and [design references](docs/REFERENCES.md) |

DIsland writes personal settings and snippets under `%LOCALAPPDATA%\DIsland`. Keep that folder, recordings, and build outputs out of Git. See the [design references](docs/REFERENCES.md) for provenance.
