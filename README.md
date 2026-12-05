# DIsland

<img src="assets/disland-logo.png" alt="DIsland mountain and sun logo" width="112">

A native Windows desktop shell with a compact island, a floating panel, desktop widgets, and a wallpaper gallery.

## Build

Use Windows 10 or 11, Visual Studio 2022 Build Tools with **Desktop development with C++**, an x64 toolchain, and a Windows SDK with C++/WinRT.

From the project folder in PowerShell:

```powershell
.\build.cmd /nopause
```

The build runs the core and native Windows tests, then writes `dist\DIsland.exe`. Exit any running DIsland before launching the new executable. The x64 source can also be built from `CMakeLists.txt`.

## Use

- Click the collapsed bar to open the panel. Middle-click it to see every panel. Press **Esc** to return to the bar.
- Use **Left/Right** to switch panels, **Up/Down** to move focus, and **Enter** to activate a control. **Space** plays or pauses when Music is focused.
- Press **Ctrl+Alt+K** for Quick Actions. Change the shortcut in **Settings → Shortcuts**.
- **Settings → Appearance** offers **Dark, Light, and Glass**. Light retains the translucent white finish previously called Clear. Earlier Tinted settings open as Dark; the earlier opaque Light opens as the new Light. Glass uses wallpaper blur.
- **Settings → Layout → Centered floating panels** is on by default. Turn it off to open expanded panels at the configured edge.
- **Settings → Updates** shows the installed version and checks for a newer tagged release. Release builds also check daily. Choose **Update and restart** to install, or **Later** to keep working. See [publishing and configuring updates](docs/UPDATES.md).
- Clipboard history is opt-in and stays in memory. **Include images and files** is a separate switch. Drop files on Shelf to keep them for the session without moving them.
- Create reusable text in **Apps → Saved snippets**. Quick Actions searches snippet names.
- Choose FFmpeg and an output folder in **Controls → Recorder setup**.

## Project layout

| Path | Contents |
| --- | --- |
| `src/` | Win32 application, rendering, and portable helpers |
| `assets/` | Original logo PNG, Windows icon, and its size generator |
| `tests/` | Portable tests, native Windows tests, and the isolated UI smoke test |
| `docs/` | [QA checklist](docs/QA.md) and [design references](docs/REFERENCES.md) |

DIsland writes personal settings and snippets under `%LOCALAPPDATA%\DIsland`. Keep that folder, recordings, and build outputs out of Git. See the [design references](docs/REFERENCES.md) for provenance.
"# DIsland" 
