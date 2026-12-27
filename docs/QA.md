# Windows acceptance checklist

Run first with Astraeus exited, without administrator privileges. Back up important settings. DIsland uses a separate configuration directory and doesn't modify Astraeus.

| Area | Expected result |
|---|---|
| Build | `build.cmd` completes; `dist\DIsland.exe` exists; portable tests pass on MSVC |
| Startup | Tray icon and compact island appear, no black rectangular background; one instance only |
| Navigation | Middle-click opens a centered 2×4 picker. Check each tile at 100% and 150% DPI. Verify saved favorites still lead to the correct panel after upgrading. |
| DPI/layout | Test 100/125/150/200% scaling; five profiles and top/bottom; no clipped tab controls; test moving monitors |
| Home | Edit name/photo/greeting, restart, verify persistence; compare C:/D: capacities with Explorer |
| Music | Test Spotify/browser/local player; play/pause/next/prev; seek; verify elapsed time and all five styles |
| Lyrics | Enable online, retry known song, check status; import valid UTF-8 .lrc; click line and verify seek; opt-out stops further lookup |
| Gallery | Choose nested folders with JPG/PNG and MP4; folder buttons and Tab preserve per-folder index; apply image and sample accent |
| Video | Test H.264 MP4 preview; configure Lively; start, pause, resume, stop; verify Lively's fullscreen/battery behavior and desktop icons |
| Glass | Compare five materials; test readable still wallpaper and missing path; verify no live screen capture |
| Widgets | Enable all independently; move, lock, resize, color, opacity, restart; compare day clock with screenshot after installing font; check other apps do not get covered |
| Widget placement | Drag unlocked widgets near work-area and other-widget edges/centers; guide matches the snap; presets clamp on small work areas; locked drags stay disabled |
| Snippets | Apps add/copy/remove/undo; Quick Actions shows names only; restart reloads; read-only file reports failure without losing the list |
| Weather | Explicit city and widget opt-in, verify correct geocoding location and temperature; disable and verify no new requests |
| Tools | Focus completes, tasks persist, file drag/drop, clipboard opt-in and clear, volume control |
| Performance | Compare idle, active media, glass and Lively separately with Task Manager; check fullscreen apps and high-DPI displays |
| Recovery | Exit via tray; confirm widgets close, no app background process remains; Lively playback may continue until explicitly stopped |

## Known gaps / risk areas

- The native MSVC build and isolated Windows smoke tests cover the recent releases. The complete manual checklist above is still broader than those automated checks.
- DirectComposition device-loss recovery, Explorer restart tray recreation, per-monitor profiles, native app notification aggregation, FPS/GPU/temperature metrics, screen recorder, QR transfer, phone deck, actual live blurred app windows, true skin-level layout duplication, provider-level lyrics variants/word timings, and a self-contained native live-wallpaper compositor are not complete. The native shell is intentionally non-invasive. No commercial NotchPixel or Hitodama binaries/assets were copied.
- Multiple widgets may overlap before the user arranges them. Snapping considers the work area and other visible widget bounds. Named multi-widget layouts and per-widget multiple instances are not implemented. Widget visibility uses foreground window class; it is heuristic and needs tests for alternative shells, Win+D, virtual desktops and transient menus. No per-monitor wallpaper selection yet.
- Saved snippets are single-line, capped at 24 entries, and stored unencrypted in the user profile with no sync. Clipboard history remains session-only and separate.
- Large wallpaper trees are scanned synchronously and can cause brief UI stalls. Only currently viewed images are decoded, thumbnails are size-limited and cache-bounded. EXIF orientation, animated image/video thumbnail extraction and a background indexer are future work.
- Windows media sessions can have missing or stale timeline/metadata; seeking depends on player capability. LRCLIB failure states are shown; network timeout or media service issues may delay shutdown. Media and weather requests run off the UI thread.
- Lively actions are asynchronous process launches. The panel reports command dispatch, not actual playback. Stop uses all-monitor close; use care if you already use Lively independently.
- DIsland is unsigned, has no installer, and no updater or auto-start registration. Build artifact available after successful local or CI compilation.

## Troubleshooting

If build fails, copy the first compiler error and its file/line from the command prompt, plus Windows SDK version. For graphics startup failure, record the message box HRESULT and GPU/driver version. For wallpaper failure, report which step (native decoder preview vs external backend command) failed, Lively version and Windows `winver` build. Do not send API keys or clipboard contents. Use the Windows debugger to view OutputDebugString diagnostics.

## 0.4 interaction checks on Windows
- Wave: play a track, compare leftward wave movement, check no baseline in played region, drag the thumb and release. Test 0%, 100%, pause, no media, and track change.
- Wallpaper: select a folder with 1, 2, 3, 5+ images; check centered card, side previews, arrows, click and Enter, nested folder tabs and Escape/back. Test reveal while desktop active and check no overlay appears over other apps. Toggle reveal off; test live wallpaper separately. Verify overlay disappears under one second and when switching apps.
- Pin: open each panel, pin, click desktop and another app, unpin; Escape closes/returns. Ctrl+P. Hold collapsed pill, move up, release; verify it stays hidden while music plays. Restore from tray and hotkey.
- Timers: start 1 min countdown, switch to stopwatch and start it, switch focus; verify independent elapsed time, pause/resume and completion beep. Reset and lap list. Change duration (resets timer).
- Widgets: check preview cards, add/remove, edit and right-click behavior. Check transparent weekday card with installed font.
- Tools: navigate each tile/back; check capture, clipboard opt-in, shelf drop, tasks, calendar, CPU/memory, microphone mute/volume, and app launches. Verify Windows settings links remain explicit external actions.

For current interaction acceptance tests, see the release-check sections below.

## Dashboard and island acceptance

- Play music and run two timers. Scroll both ways around the compact island; check that the clock, both music views and both timers are reachable. Repeat while charging or recording.
- Hover over Lyrics and Spectrum. Leave before and after the delay, seek in the mini-player, enter Karaoke, move the pointer away, and press Escape. Click the cover to check the full Music layout.
- Choose a directory containing two animated GIFs. Skip a song, pause, seek, and resume: only a song change should select another GIF. Then choose a single file and verify it stays fixed across songs.
- Open Shelf and enable rich clipboard history. Search and select items in each section separately. Drop a Shelf file on Explorer, copy a clipboard image, remove a file entry and undo. Confirm the disk file is untouched.
- Switch between the two Dashboard layouts. Edit the avatar, including an animated GIF. Open Power and back out of a confirmation. Expand This Week and cross December/January in both directions. Edit the city and verify the displayed location.
- Start concurrent timers and flip between them. Change the Bento order, hide and replace a tile, restart, and verify the result. Check that the timer clocks continue when their tile is hidden.
- Pin a screenshot action and an application, restart, launch each from its tile, then unpin. Verify deleting a shortcut on disk does not crash the Apps panel.
# Shelf, Clipboard, and appearance release checks

- The daily-use smoke test exercises Shelf filtering, removal Undo in both file panels, and delivery of the Quick Actions hotkey message. The harness does not register the production shortcut or touch the desktop clipboard.
- For an idle spot check, run `tests/measure-idle.ps1` on an isolated QA executable. One matched 20-second hidden-idle sample reported 15.6 ms of process CPU time for each build. The new scheduler requests longer idle intervals, but this sample did not resolve a CPU saving. GPU load, battery life, and panel-open times were not benchmarked.

- The isolated desktop smoke test also checks file checkbox and marquee selection, entry-only removal, and panel hide/restore with a simulated OLE drop outcome. It checks the widget with ordinary, maximized framed, and borderless fullscreen fixtures on the same monitor. Real Explorer drops and multi-monitor behavior are separate desktop checks.

- `build.cmd /nopause` runs the portable tests and the native Windows release tests. The Windows tests use in-memory clipboard format fixtures (Unicode, files, bitmap, and PNG) and a temporary Startup folder; they never write to the Windows clipboard or the real Startup folder.
- `powershell -NoProfile -ExecutionPolicy Bypass -File .\tests\check-release-ui.ps1` builds a separate QA instance with isolated settings, a temporary Startup folder, and simulated hover input. It checks hover visibility without taking focus, the middle-click picker, first-launch startup opt-out, and persistence of byte-for-byte profile and GIF imports after the originals move.
- For an interactive drop check, use a disposable file and drag it from the Shelf into an empty Explorer folder. Verify the original remains. Check Escape and drag from Clipboard into compatible text and image apps. If testing on your own desktop, use non-sensitive test values and remember that clicking **Copy** replaces the Windows clipboard.
- In Music, open both available layouts with a multiframe GIF, play and pause media, wait longer than the frame delay, and resume; verify it holds then continues. The portable clock test covers pause and remaining frame time without requiring active playback.
- Try all five styles with all four modes. Compare two blue wallpapers with different brightness and toggle the Windows app theme. Check both settings after restart. Glass uses wallpaper blur.

# Widget snapping and saved snippets release checks

- The isolated smoke test now forces a failed snippet write by placing a directory at `snippets.txt`. It verifies that the in-memory list is unchanged and no `.tmp` file remains. It then opens the real snippet file without delete sharing to force a failed removal and verifies that every entry stays.
- The same test adds two snippets containing a tab, a backslash, and non-ASCII text; removes and undoes one; checks the escaped file format; prepends a UTF-8 BOM; restarts; and verifies that both entries and their exact text reload. Quick Actions must expose `Copy snippet: <name>` but no snippet body.
- The smoke waits for the widget window handle before checking visibility, so a startup lookup race cannot mask a widget that never appears. This check caught a hidden `CicLoaderWndClass` helper being used as the z-order anchor; `SetWindowPos` rejected it with access denied. Widgets now anchor directly above the desktop, with a non-topmost fallback.
- For widget placement, the harness applies center and bottom-right presets, checks the window rectangle and saved X/Y, then sends a real `WM_MOVING` rectangle 3 px from the work-area right edge. It verifies the snap, checks the guide window's layered/click-through/tool/no-activate styles and that focus did not change, and hides the guide.
- Manual checks: drag an unlocked widget near every work-area edge and center, another visible widget, and across monitors at different DPI. Release and restart; confirm the guide matches the edge and disappears on release, Escape, cancel, and display changes. Confirm a locked widget refuses direct dragging but moves from the preset grid.
- Manual snippet checks: add a tab and non-ASCII text, copy it from Quick Actions into Notepad, restart, remove it, and Undo. Make `snippets.txt` read-only and confirm the error message and unchanged list. Real Explorer drops, the physical multi-monitor path, and the Windows clipboard remain manual checks; the harness does not modify the real clipboard, Startup folder, settings, or running release.

## Centered panels and footer checks

- In the isolated smoke, Clipboard opens in the middle of the work area. Points inside the visible panel receive clicks; points immediately above and below it are transparent. Escape restores the collapsed bar at its original edge.
- Open a centered panel by clicking the collapsed bottom notch. Check that the outgoing notch fades as the footer appears, without being cut off partway through. Repeat with the bar at the top and with animations off.
- The opening test also compares the window's screen bounds and swap-chain dimensions on each draw, before presentation. They must stay fixed while the visible notch expands into a centered panel. On a second application behind the collapsed notch, check that clicking outside the visible notch reaches that application.
- To check what reaches the screen, run `.\tests\check-opening-frames.ps1 -Root <QA artifacts directory>` on an unlocked Windows desktop after the UI smoke exits. It places a solid background behind the isolated app and samples a screen column on four opens. It fails on a sampled blank frame or an uncentered final panel. Repeat with `-Top` for a top-edge notch.
- Follow Clipboard → Shelf → Apps, then use the wheel over the footer to navigate. The smoke uses the real click targets, including the compact chevron, and checks wrap from Settings to Home with animations and labels off. It also checks Quick Actions, rejects queued clicks on the previous panel and wheel input outside the visible panel, and tests the toolbar and video controls on short panels.
- On the desktop, switch between narrow and wide panels and watch the icons slide underneath the active marker. Try both placements of the collapsed bar and monitors with different scaling. Check that a wheel gesture over a file list or the wallpaper preview still controls that content, while a gesture over the footer switches panels.

## Settings and keyboard polish

- Check the six Settings categories and the Dark, Light, and Glass swatches. Check centering by default, the top and bottom edge with centering off, and the final preference after restart. Open recorder setup in Controls without starting a recording and verify the custom frame-rate control. The isolated Updates check exercises the actual embedded helper against fixture release metadata and dismisses the native prompt with Later.
- Use Left/Right through Clipboard and Shelf, including two quick presses while the footer is moving. Use Up/Down to focus controls, Ctrl+Left/Right to adjust a slider, and Enter to activate a focused button. Test Space in Music with a repeat message; the fixture counts playback commands without using the live media session. Quick Actions and profile editing keep their own keys.
- On the desktop, compare all five styles over bright, dark and busy backgrounds. Check hover, selection and focus. Repeat the Music shortcut test with a live media session.


## Dashboard morphing and batch Shelf regression checklist

- On a Windows 10/11 build, open the default Dashboard at normal size and 100%, 125%, and 150% DPI. Confirm all six default cards fit, the month and weekday labels do not overlap, and the task button remains at the bottom. Verify smaller/customized layouts scroll without clipped controls.
- Click System and verify the header/navigation disappear, Neofetch dimensions fit the information, and Back/Esc return to the dashboard. Select Graphical in Settings → Layout → Dashboard, reopen System, and verify CPU history, RAM, and per-drive usage reflect actual telemetry. Confirm selection survives restart. Verify avatar editing through the dashboard avatar popover.
- Click Power, verify the four actions replace the Dashboard and Back/Esc restore it. Cancel restart/shutdown confirmation; do not execute destructive actions in automated tests. Verify lock/sleep using a disposable test session if desired.
- Flip through all three timer modes while timers are stopped and running. Confirm independent clock state and no panel resize. Check theme and hover/press transitions across Settings, Controls, Dashboard, Music and Shelf; disable animations and reduced motion to verify immediate button states.
- Drop several disposable files/folders of different types together. Check automatic selection, group counts/collapse, All, group selection, Ctrl-click, Shift-click and Ctrl-drag marquee. Drag a selected row out to an empty Explorer directory: all selected references should be copied together, original files unchanged. Cancel an outbound drag and check selection persists. Check Delete/Undo and Clear Shelf/Undo, filter isolation, capacity limit, and double-click/Open/Reveal.
- Test mixed file extensions and folders in the same native CF_HDROP batch. Clipboard text/image payloads are separate operations, not combined file batches. Windows smoke checks are required before a release build.

## Windows playback and desktop regression checks

- Enable Music apps only. Play a browser video, then start a song in a desktop player. Verify that DIsland follows the player. With the song paused, the browser must not drive the spectrum. Test a player that omits transport flags, with its queue both open and closed.
- In fullscreen, cycle all four views at different DPI settings. Check each visualizer placement, the paused idle timeout, drag and release across the CD rim, keyboard seeking, and reduced motion.
- Enable several widgets. Press Win+D twice with a normal window, with a maximized window and after restarting Explorer. Check that widgets stay below applications, above the desktop and hidden on a monitor covered by fullscreen playback.
- Select the same video after restarting DIsland. Check the Lively library count, including a custom library and two different videos with the same filename. Cancel a pending lookup by selecting a static wallpaper.
- Press Alt+Enter. Test nested functions, conversion examples and F1. Press Esc twice to close the help and then the calculator.

- Launch with a previous configuration that enabled the replacement taskbar. Confirm that Windows keeps the entire work area it normally uses and the Windows key opens native Start. Check the tray icon, Quick Actions and Controls → Notifications.
- Pause on a timed line and select Top, Center and Bottom in the Visualizer. Verify immediate changes to alignment, size, context, spacing and shading. Check both a silent intro and a blank timed line. Browse plain lyrics without seeking, then load a timed .lrc and click a row to seek.
- Feed identical audio to Bars and Audio spectrum at 420 × 170. The outside bars should keep their coordinates when lyrics are off or at any of the three positions. At full input the peak height is 145 DIPs. Both styles use 5.44 DIPs of width on an 8 DIP pitch. Repeat at different display scales.
- Enable Use full desktop edge on each of the five visualizers. Check all four edges on a second monitor, including a negative origin and mixed DPI. Move the Windows taskbar or change resolution. The widget should follow the work area without covering the taskbar. Turn the option off and check that the saved floating dimensions and position return.
- At 1363 × 170 DIPs on the bottom edge, check that centered lyrics take approximately one fifth of the span and the two sides mirror each other. Short text should have about 30 DIPs between row centers. A long line can wrap without moving the bars. Check the seek targets with the widget on both side edges.
- Choose Split date in Clock. Verify the upper-right placement, transparent background, two-digit hours, raised AM/PM, vertical rule and stacked date. Toggle the date and 24-hour time, resize and restart, then return to Classic and verify that its old layout is intact.
- With Lively volume at 37%, mute from the gallery and unmute from Wallpaper settings. Confirm the level returns to 37%, even after restarting DIsland. Check the Windows mixer, playback position and library count remain unchanged.

## Optional setup and desktop tools

- With no components installed, apply a local MP4. Cancel the chooser, reopen and select Frame Rust. Cancel its download. Verify that no wallpaper changes and that Apply offers setup again. Repeat with Lively and complete the normal desktop installer. Verify detection after relaunch.
- In Settings → Updates install Frame Rust. Verify no wallpaper changes until Apply. Test a Unicode filename containing spaces, audio controls, Pause and Restart, switching players, Explorer restart, exiting and replay after relaunch. Check for one worker and no extra tray. Verify that a stopped wallpaper stays stopped.
- Use Record from Controls, the dashboard and Ctrl+Alt+R with FFmpeg missing. Decline twice, then approve setup. Check the download, automatic executable detection, full and region captures, sound and finalization. Confirm that installation from Updates never records. Test an offline retry and a pre-existing FFmpeg path.
- Right-click Keep Awake and try each duration, display setting and battery override. Check power requests with powercfg /requests during a recording and after exit. Explicit sleep must remain possible.
- Open Alt+N, enter a multiline note, create another, search by body, navigate with arrows, use the checklist, task, calculator and export shortcuts, then reopen after restart. Check that pinning prevents focus loss from hiding the editor and that a blocked save preserves edits.
- Enable Start with Windows. Launch a new build from another folder during recording. Verify one tray icon, a playable finalized recording, preserved notes, one updated DIsland-managed shortcut and functioning hotkeys. Repeat with startup disabled and with an unrelated DIsland.lnk. Check that neither changes.
