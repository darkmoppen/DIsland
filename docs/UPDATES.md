# Updating the portable Windows app

Open **Settings → Updates** for the installed version, the result of the last check in this session, and **Check for updates**. Release builds also check at startup if due and once per 24 hours while running. The last attempt is remembered across restarts. Checks, downloads and verification run outside the UI thread.

When a newer stable release is available, choose **Update and restart** or **Later**. Later leaves the current executable in place; a manual check can bring the offer back immediately. Finish any recording before accepting a restart.

The app reads the latest release from its compiled-in public GitHub repository. It accepts only published `vX.Y.Z` releases and one uploaded asset named `DIsland.exe`. It compares the version numerically, verifies the fixed repository/tag download URL, and checks the file length and SHA256 against GitHub's release asset metadata. A missing digest, a changed digest after the prompt, an unexpected redirect or a partial download cancels the update. A checksum supplied inside the download is not used. GitHub and the configured repository's release maintainers are the trust boundary.

The helper stages the download next to the running executable. It verifies it before asking DIsland to exit, keeps the old executable through the restart, and verifies the installed path again before launch. The new process must acknowledge that its main window and services have initialized within 60 seconds. If it fails, the helper restores and relaunches the previous executable. Updates preserve the executable's original path and filename and leave personal settings in place.

The containing directory must be writable. There is no elevation prompt. The single executable contains the helper script; it runs with the Windows PowerShell 5.1 included in Windows 10/11. If policy blocks PowerShell or the directory is read-only, use a manual download. If Windows prevents rollback, the helper reports the backup path. After an interrupted installation (for example, power loss), close DIsland and recover `previous.exe` from the sibling `.disland-update-<id>` directory if needed.

## Building releases

`VERSION` sets the app, Windows resource, and CMake project versions. Use three decimal components with no leading zeros; each must fit in a Windows version-resource field (0–65535).

- **Local, no repository:** `.\build.cmd /nopause` or configure CMake normally. The app reports that no release repository is configured and sends no update requests.
- **Direct build:** set `DISLAND_RELEASE_REPOSITORY` to the public repository's `owner/name` before running `build.cmd`.
- **CMake:** supply `-DDISLAND_RELEASE_REPOSITORY=owner/name` at configure time. Use the repository's actual spelling. No token or writable runtime feed setting is needed.
- **Tag workflow:** in a repository rooted at this project, a pushed `vX.Y.Z` tag must exactly match `VERSION`. The workflow builds x64 for that repository, runs CTest, uploads `DIsland.exe` to a draft release, compares GitHub's asset digest to the built bytes, then publishes the release. If draft verification fails, inspect the draft before retrying. Ordinary builds do not create or publish releases.

Run `powershell -NoProfile -File tests\update_tests.ps1` to exercise release selection, redirect policy, checksum rejection, replacement and rollback with local fixtures. Both supported Windows builds also include this suite.
