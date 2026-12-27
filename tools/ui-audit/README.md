# Disland UI audit for Windows

The runner builds the Disland source in a temporary folder, opens the audit copy, exercises test scenarios, and creates a screenshot report. It targets the Disland 0.10.0 desktop revision packaged with this runner. Use the folder that contains `build.cmd`, `VERSION`, and `src`.

The appearance checks run all five styles through four color modes using two blue sample wallpapers. They compare the resolved tone, panel hue and saved style. The fixture changes only its own background. Use the manual scenario for live Windows app theme changes.

## Run

1. Use the files in the source package’s tools/ui-audit directory. Keep the PowerShell, C#, and C++ probe files together.
2. Close any running copy of Disland so its windows do not overlap the audit. Close or minimize other windows and leave Windows signed in and unlocked. Keep the pointer away from the app while the audit is running. A spare monitor or a clean Windows test session works well.
3. Open **64-bit Windows PowerShell 5.1** and run the following from the extracted audit folder. Use the same Visual Studio Build Tools and Windows SDK needed by Disland's normal `build.cmd`.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Invoke-DislandAudit.ps1 -SourceRoot "C:\Users\YourName\Downloads\DISLAND-source" -OutputDirectory .\AuditResults -OpenReport
```

The script builds first, then prints scenario IDs as it visits them. You can minimize the PowerShell window during the build. The report path and ZIP path are printed at the end. The default output is `Desktop\Disland-Audits`.

| Optional argument | Purpose |
| --- | --- |
| `-OutputDirectory "D:\AuditResults"` | Store the report and separate ZIP in a specific directory. |
| `-ReferenceDirectory "D:\DislandReferences"` | Include your PNG references beside matching captures. |
| `-RunExistingSmoke` | Also run the source tree's `tests\check-release-ui.ps1`. This adds its own build and log. |
| `-OpenReport` | Open the finished HTML report in your browser. |

If the build fails, the runner prints the first compiler diagnostics in PowerShell and packages the full output in `build.log`. A failed build produces a diagnostic report with zero screenshots. Paths and file sizes are printed after the runner verifies each file exists. The runner applies the two known December 18 source fixes, when needed, in its temporary copy.

The automated runner raises its own Settings and widget windows for screenshots without activating them. Use the normal Disland build to test stacking, Win+D, and fullscreen visibility. For manual live captures, move other windows out of the way.

### Capture a running copy without compiling

Start Disland, make sure only one copy is running, and run:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\Invoke-DislandAudit.ps1 -LiveCapture -OutputDirectory .\AuditResults -OpenReport
```

Enter a short screen label, such as `dashboard`, and switch to that view within six seconds. The runner captures visible Disland windows. Enter more labels for other views, then press Enter on a blank label to generate the report. This mode gathers screenshots from the installed app while you navigate it. The automatic tests and animation sampling require the audit build.

## Review or share a run

| File | Contents |
| --- | --- |
| `report.html` | Scenario list, screenshots, animation strips, references, and manual checks. Open it locally after extracting the report ZIP. |
| `coverage.csv` | Filterable list of scenarios, actions, results, image counts, and coverage notes. |
| `coverage.json` | App version, source hash, Windows version, measured screen bounds, state checks, captured control rectangles, labels, and frame times. |
| `snapshots\` | Cropped PNGs of the actual Direct2D windows produced by the audit build. |
| `references\` | Optional supplied reference images copied into the report. |
| `build.log` | Disland compiler and test output. `release-smoke.log` is added when requested. |

Upload the **generated report ZIP** after reviewing it for anything personal. Transparent windows can reveal wallpaper, icons, or windows behind them. The source build log may list machine paths.

## Compare with the approved preview or source references

Name each reference PNG after the scenario ID, for example `dashboard.png`, `music-playing.png`, `shelf.png`, or `notification-alerts.png`. Put them in the folder passed to `-ReferenceDirectory`. Use the same monitor resolution and DPI when taking a baseline from an older Disland build. Caelestia and preview frames can be compared for visual design and flow even when dimensions differ. To compare several originals for the same screen, include one per case in the report and attach the other labeled images alongside the ZIP.

Compare framing, spacing, type, contrast, edges, information order, clipping and controls. For animations compare the strip and requested versus observed sampling times. Frames show the current Windows compositor output, and their timestamps have scheduling and capture latency. The idle process sample is a short diagnostic taken from the audit executable.

## What the run verifies

- **Passed** records an explicit state assertion following a button, keyboard message, or fixture transition. The method field identifies the source of that transition.
- **Captured** records a visual state. Review its appearance and the labels and control regions in the report.
- **Failed** records an action or expected state the audit could not reproduce. **Blocked** records unavailable capture evidence. Report notes include the reason when available.
- **Manual** identifies real Windows, device, or persistence behavior that needs a separate check. The automated run uses fixtures for network devices, media, audio bands, recording, battery and other externally supplied data. It exercises many known controls and inventories the remaining rendered click and slider regions. For native menus and glyph-only controls, refer to the screenshots and manual cases.

The audit uses separate settings and temporary files. The fixture bypasses the global shortcuts, uses synthetic recording and process candidates, and intercepts clipboard writes. It does not apply a wallpaper, change the network, record the display, or close other applications during default traversal. The manual section describes the live checks for Windows 10 and 11, Win+D, hardware, FFmpeg, and operations that can change system state.
