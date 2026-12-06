@echo off
if /i "%~1"=="--bootstrap" goto :bootstrap
if /i "%~1"=="--compile-worker" goto :compile_worker
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || goto :badfolder
if not defined DI_DIST set "DI_DIST=dist"
set "DI_LOG=%~dp0build-log.txt"
>"%DI_LOG%" echo DIsland x64 build - %DATE% %TIME%
if errorlevel 1 goto :badlog
if not exist "src\main.cpp" goto :badfolder
if not exist "src\disland.rc" goto :badfolder
if not exist "assets\disland.ico" goto :badfolder
if not exist "tests\core_tests.cpp" goto :badfolder

echo [1/5] Locating Visual C++ x64 tools...
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto :existing_env
set "DI_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%DI_VSWHERE%" goto :missingtools
set "DI_VS="
for /f "usebackq delims=" %%I in (`"%DI_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "DI_VS=%%I"
if not defined DI_VS goto :missingtools
set "DI_VCVARS=%DI_VS%\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%DI_VCVARS%" goto :missingtools
>>"%DI_LOG%" echo Toolchain: "%DI_VCVARS%"
echo Compiling in an isolated command process. Output is recorded in build-log.txt.
"%ComSpec%" /d /s /c ""%~f0" --bootstrap" >>"%DI_LOG%" 2>&1
set "DI_RESULT=%ERRORLEVEL%"
goto :report

:existing_env
echo Using the existing x64 developer environment.
"%ComSpec%" /d /s /c ""%~f0" --compile-worker" >>"%DI_LOG%" 2>&1
set "DI_RESULT=%ERRORLEVEL%"
goto :report

:missingtools
>>"%DI_LOG%" echo ERROR: Visual Studio C++ x64 tools not found. Install Desktop development with C++ and a Windows SDK, or launch from an x64 Native Tools Command Prompt.
set "DI_RESULT=1"
:report
echo.
type "%DI_LOG%"
echo.
if not "%DI_RESULT%"=="0" goto :outerfail
findstr /x /c:"Worker completed successfully." "%DI_LOG%" >nul
if errorlevel 1 goto :outerfail
if not exist "%DI_DIST%\DIsland.exe" goto :outerfail
echo BUILD SUCCESS: "%~dp0%DI_DIST%\DIsland.exe"
echo Log: "%DI_LOG%"
if /i not "%~1"=="/nopause" pause
exit /b 0

:outerfail
echo BUILD FAILED. An existing dist executable may be from an older build.
echo Send "%DI_LOG%" for diagnosis.
if /i not "%~1"=="/nopause" pause
exit /b 1

:badfolder
echo ERROR: Place build.cmd beside CMakeLists.txt in the fully extracted DIsland folder.
if /i not "%~1"=="/nopause" pause
exit /b 1
:badlog
echo ERROR: Cannot create build-log.txt in this folder.
if /i not "%~1"=="/nopause" pause
exit /b 1

:bootstrap
rem No SETLOCAL before the developer environment is initialized in this child.
if not defined DI_VCVARS exit /b 1
call "%DI_VCVARS%"
@echo off
if errorlevel 1 exit /b 1
goto :compile_worker

:compile_worker
@echo off
setlocal EnableExtensions DisableDelayedExpansion
cd /d "%~dp0" || exit /b 1
if not defined DI_DIST set "DI_DIST=dist"
rem The worker starts AFTER vcvars64.bat. It never depends on parent-local variables.
if /i not "%VSCMD_ARG_TGT_ARCH%"=="x64" echo WARNING: x64 target not confirmed by VSCMD_ARG_TGT_ARCH.
where cl.exe || exit /b 1
where rc.exe || exit /b 1
echo Target architecture: %VSCMD_ARG_TGT_ARCH%
echo Windows SDK: %WindowsSDKVersion%
if not exist "build-direct" mkdir "build-direct"
if not exist "build-direct" exit /b 1
if exist "build-direct\DIsland.exe" del /q "build-direct\DIsland.exe"
if exist "build-direct\DIsland.exe" exit /b 1
if exist "build-direct\core_tests.exe" del /q "build-direct\core_tests.exe"
if exist "build-direct\core_tests.exe" exit /b 1
if exist "build-direct\launcher_pins_tests.exe" del /q "build-direct\launcher_pins_tests.exe"
if exist "build-direct\launcher_pins_tests.exe" exit /b 1
if exist "build-direct\disland.res" del /q "build-direct\disland.res"
if exist "build-direct\disland.res" exit /b 1

echo [2/5] Compiling resources...
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File tools\update-config.ps1 -OutputDirectory build-direct
if errorlevel 1 exit /b 1
rc /nologo /I assets /I src /I build-direct /fo build-direct\disland.res src\disland.rc
if errorlevel 1 exit /b 1
if not exist "build-direct\disland.res" exit /b 1

echo [3/5] Compiling and linking DIsland...
cl /nologo /std:c++20 /O2 /MT /EHsc /permissive- /utf-8 /W3 /bigobj /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 /Iassets /Ibuild-direct /Fo:build-direct\main.obj /Fe:build-direct\DIsland.exe src\main.cpp build-direct\disland.res /link /SUBSYSTEM:WINDOWS d3d11.lib dxgi.lib d2d1.lib dwrite.lib dcomp.lib dxguid.lib windowscodecs.lib dwmapi.lib ole32.lib oleaut32.lib uuid.lib shell32.lib shlwapi.lib user32.lib gdi32.lib advapi32.lib comdlg32.lib winhttp.lib windowsapp.lib runtimeobject.lib mfplat.lib mfplay.lib mfuuid.lib wlanapi.lib powrprof.lib wbemuuid.lib
if errorlevel 1 exit /b 1
if not exist "build-direct\DIsland.exe" exit /b 1

echo [4/5] Building and running core and Windows release tests...
cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /Fo:build-direct\core_tests.obj /Fe:build-direct\core_tests.exe tests\core_tests.cpp
if errorlevel 1 exit /b 1
if not exist "build-direct\core_tests.exe" exit /b 1
build-direct\core_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /Fo:build-direct\launcher_pins_tests.obj /Fe:build-direct\launcher_pins_tests.exe tests\launcher_pins_tests.cpp
if errorlevel 1 exit /b 1
if not exist "build-direct\launcher_pins_tests.exe" exit /b 1
build-direct\launcher_pins_tests.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /O2 /MT /EHsc /utf-8 /W3 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Fo:build-direct\windows_release_tests.obj /Fe:build-direct\windows_release_tests.exe tests\windows_release_tests.cpp /link ole32.lib uuid.lib windowscodecs.lib shell32.lib shlwapi.lib user32.lib gdi32.lib advapi32.lib
if errorlevel 1 exit /b 1
build-direct\windows_release_tests.exe
if errorlevel 1 exit /b 1
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File tests\update_tests.ps1
if errorlevel 1 exit /b 1

echo [5/5] Copying executable...
if not exist "%DI_DIST%" mkdir "%DI_DIST%"
copy /y "build-direct\DIsland.exe" "%DI_DIST%\DIsland.exe"
if errorlevel 1 exit /b 1
if not exist "%DI_DIST%\DIsland.exe" exit /b 1
echo Worker completed successfully.
exit /b 0
