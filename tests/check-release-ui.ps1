param([string]$SourceRoot = (Split-Path $PSScriptRoot -Parent))
$ErrorActionPreference = 'Stop'
$id = [Guid]::NewGuid().ToString('N')
$root = Join-Path $env:LOCALAPPDATA "Temp\opencode\disland-release-$id"
$state = Join-Path $root 'settings'
$startup = Join-Path $root 'startup'
$fixture = Join-Path $root 'fixtures'
New-Item -ItemType Directory -Path $root,$state,$startup,$fixture | Out-Null
foreach ($part in 'src','assets','tests','tools','VERSION','build.cmd') {
    Copy-Item -LiteralPath (Join-Path $SourceRoot $part) -Destination $root -Recurse
}

# Only the QA copy can use the test state, window class, and shortcut location.
$title = "DIsland Release QA $id"
$className = "DIslandReleaseQa$id"
$widgetClass = "DIslandWidgetQa$id"
$guideClass = "DIslandSnapGuideQa$id"
$stateLiteral = $state.Replace('\','\\')
$startupLiteral = $startup.Replace('\','\\')
$main = Join-Path $root 'src\main.cpp'
$src = [IO.File]::ReadAllText($main)
$mediaHeader=Join-Path $root 'src\media.hpp'
$mediaSource=[IO.File]::ReadAllText($mediaHeader)
$mediaSource=$mediaSource.Replace('Media():worker([this](std::stop_token s){run(s);}){}','Media()=default;')
$mediaSource=$mediaSource.Replace('MediaState get(){',@'
int qaSeeks=0;double qaSeek=-1;void qaState(MediaState s){state=std::move(s);}
bool qaLateArt(const std::wstring& path){
 using namespace winrt::Windows::Storage::Streams;
 struct Props{IRandomAccessStreamReference ref{nullptr};IRandomAccessStreamReference Thumbnail()const{return ref;}} props;
 std::ifstream in(std::filesystem::path(path),std::ios::binary);std::vector<uint8_t> png((std::istreambuf_iterator<char>(in)),{});
 if(png.empty())return false;
 auto publish=[&](const std::vector<uint8_t>& bytes){InMemoryRandomAccessStream data;DataWriter writer(data.GetOutputStreamAt(0));writer.WriteBytes(bytes);writer.StoreAsync().get();writer.DetachStream();data.Seek(0);props.ref=RandomAccessStreamReference::CreateFromStream(data);return readArt(props,state);};
 if(!publish(png))return false;auto first=state.art;state.art.clear();artSchedule.reset();props.ref=nullptr;
 if(readArt(props,state))return false;artSchedule.finish(0,false);
 if(artSchedule.due(.2)||!artSchedule.due(1)||publish({0,1,2}))return false;
 return publish(png)&&state.art!=first&&std::filesystem::file_size(state.art)==png.size();
}
MediaState get(){
'@)
$mediaSource=$mediaSource.Replace('void command(int n,double v=0){','void command(int n,double v=0){if(n==3){++qaSeeks;qaSeek=v;state.pos=v;state.stamp=std::chrono::steady_clock::now();}return;')
[IO.File]::WriteAllText($mediaHeader,$mediaSource)
$compactHeader=Join-Path $root 'src\compact_music.inl'
[IO.File]::WriteAllText($compactHeader,([IO.File]::ReadAllText($compactHeader)).Replace('bool over=di::insideBounds(v,p.x,p.y);','bool over=qaMusicOver;'))
$src=$src.Replace('di::MusicPreferences musicPrefs;', 'bool qaMusicOver=false;di::MusicPreferences musicPrefs;')
$src = $src.Replace('DIsland-single-instance',"DIsland-release-qa-$id").Replace('DIslandMain',$className).Replace('DIslandSnapGuides',$guideClass).Replace('DIslandWidget',$widgetClass)
$src = $src.Replace('L"DIsland",WS_POPUP',('L"'+$title+'",WS_POPUP'))
$src = $src.Replace('signInFolder=di::startupFolder();',('signInFolder=std::filesystem::path(L"'+$startupLiteral+'");'))
$cursorProbe = 'over=GetCursorPos(&pointer)&&di::insideBounds(anchored(targetW,targetH,targetGap),pointer.x,pointer.y);'
if (!$src.Contains($cursorProbe)) { throw 'Could not find the QA cursor seam' }
$src = $src.Replace($cursorProbe,'over=qaHover;')
$src = $src.Replace('bool updateVisibility(){','bool qaHover=false; bool updateVisibility(){')
$src = $src.Replace('case WM_TIMER:','case WM_APP+42:a->qaHover=(w!=0);return 0; case WM_TIMER:')
$src = $src.Replace('case WM_APP+42:', 'case WM_APP+43:qaWidgetForegroundHandle=reinterpret_cast<HWND>(w);return 0; case WM_APP+42:')
$src = $src.Replace('HWND f=GetForegroundWindow();if(!f)return desktopLast;','if(!qaWidgetForegroundHandle)return desktopLast=true; HWND f=qaWidgetForeground();if(!f)return desktopLast;')
$src = $src.Replace('widgetFullscreenMonitor(GetForegroundWindow())','widgetFullscreenMonitor(qaWidgetForeground())')
# Charging can change the idle width while the picker test is running.
$src = $src.Replace('if(plugged&&!chargeDismissedForPlug&&batteryPct>=0&&batteryPct<100)mask|=di::activityBit(di::Charging);','')
$testTransfer = $src.Contains('bool beginFileMarquee') -or $src.Contains('struct FileMarquee')
$testPolish = $src.Contains('void registerPaletteShortcut') -or $src.Contains('registerPaletteShortcut(paletteChoice,false);')
$testCustomize = $testTransfer -and $testPolish -and $src.Contains('applyWidgetPreset') -and $src.Contains('loadSnippets')
$testSettings = $testCustomize -and [IO.File]::ReadAllText((Join-Path $root 'tests\transfer_ui_fixture.inl')).Contains('qaSettingsLabel')
$testCenteredOpening = $testSettings -and $src.Contains('const bool footerVisible=sceneFooter&&vh*unit>=footerHeight;')
if ($testTransfer) {
    $testMacro = if($testPolish){'#define DI_POLISH_UI_FIXTURE'+[Environment]::NewLine}else{''}
    if($testCustomize){$testMacro += '#define DI_CUSTOMIZE_UI_FIXTURE'+[Environment]::NewLine}
    if($testSettings){
        $testMacro += '#define DI_SETTINGS_UI_FIXTURE'+[Environment]::NewLine
        $src = $src.Replace('media.command(0);','qaPlayPauseCount+=1;')
        # Recorder setup needs no live device discovery. A Bluetooth enumeration
        # may still be in flight while the smoke test closes the app.
        $src = $src.Replace('controlView=0;controlService.refreshSystem();controlService.scanWifi(false);controlService.scanBt();','controlView=0;')
        $render = Join-Path $root 'src\render.hpp'
        $renderer = [IO.File]::ReadAllText($render)
        $renderer = $renderer.Replace('Graphics& g;HWND hwnd;', 'std::vector<std::pair<std::wstring,D2D1_RECT_F>> qaLabels; Graphics& g;HWND hwnd; bool qaSettingsSurface(){wchar_t name[40]{};GetClassNameW(hwnd,name,40);return !wcscmp(name,L"DIslandSettings");}')
        $renderer = $renderer.Replace('void beginScene(int pw,int ph){','void beginScene(int pw,int ph){qaLabels.clear();')
        $renderer = $renderer.Replace('void begin(){resize();','void begin(){if(qaSettingsSurface())qaLabels.clear();resize();')
        $renderer = $renderer.Replace('if(r.right<=r.left||r.bottom<=r.top||s.empty())return;FormatKey','if(r.right<=r.left||r.bottom<=r.top||s.empty())return;if(sceneW||qaSettingsSurface())qaLabels.emplace_back(s,r);FormatKey')
        [IO.File]::WriteAllText($render,$renderer)
    }
    if($testCenteredOpening){
        $testMacro += '#define DI_OPENING_UI_FIXTURE'+[Environment]::NewLine
        $guard = 'const bool footerVisible=sceneFooter&&vh*unit>=footerHeight;'
        $clip = 'c.d->PushAxisAlignedClip(rect(xx,yy,vw*unit,std::max(1.f,vh*unit-footerHeight)),D2D1_ANTIALIAS_MODE_ALIASED);'
        $blit = 'c.blit(outgoingScene.Get(),ox+slide.outgoing,oy+(outgoingPanel&&!scenePanel?openDirection*24.f*effect:0.f),fade.oldOpacity);'
        if(!$src.Contains($clip) -or !$src.Contains($blit)){throw 'Missing centered opening render seam'}
        $src = $src.Replace($guard,$guard+'bool qaFooterClip=false;')
        $src = $src.Replace($clip,('{qaFooterClip=true;'+$clip+'}'))
        $src = $src.Replace($blit,('if(targetCentered&&scenePanel&&!outgoingPanel&&outgoingBottom&&footerVisible&&fade.oldOpacity>.1f){qaOpeningState|=1;if(qaFooterClip&&oy>=yy+vh*unit-footerHeight-.5f)qaOpeningState|=2;}'+$blit))
        $present = 'position();auto&c=*cv;c.begin();'
        if(!$src.Contains($present)){throw 'Missing QA presentation seam'}
        $src = $src.Replace($present,'position();if(qaWatchHost)qaCheckHost();auto&c=*cv;c.begin();')
    }
    $src = $src.Replace('#include "transfer_panels.inl"', ('#include "transfer_panels.inl"'+[Environment]::NewLine+$testMacro+'#include "../tests/transfer_ui_fixture.inl"'))
    $src = $src.Replace('case WM_APP+42:', 'case WM_APP+44:return a->qaTransfer(w,l); case WM_APP+42:')
    $src = $src.Replace('AddClipboardFormatListener(hwnd);','') # Do not listen to the user clipboard during QA.
    $panels = Join-Path $root 'src\transfer_panels.inl'
    $panelsSource = [IO.File]::ReadAllText($panels)
    if (!$panelsSource.Contains('auto hr=dragClip(item,&effect);')) { throw 'Missing QA drop-target seam' }
    [IO.File]::WriteAllText($panels,$panelsSource.Replace('auto hr=dragClip(item,&effect);','auto hr=qaDrop(item,&effect);').Replace('copyClip(hwnd,','qaCopy(hwnd,'))
}
if($testPolish) {
    # Send WM_HOTKEY directly; registering a desktop-wide test shortcut
    # could conflict with the running app or another program.
    $src = $src.Replace('registerCalculator();','calcRegistered=false;')
    $src = $src.Replace('registerPaletteShortcut(paletteChoice,false);','registeredPalette=0;')
}
[IO.File]::WriteAllText($main,$src)
$win = Join-Path $root 'src\win.hpp'
$header = [IO.File]::ReadAllText($win)
$redirect = 's=L"'+$stateLiteral+'";'
$header = $header.Replace('s+=L"\\DIsland";',$redirect)
$header = $header.Replace('inline bool fullscreen(){HWND w=GetForegroundWindow();',
    'inline HWND qaWidgetForegroundHandle=nullptr; inline HWND qaWidgetForeground(){return qaWidgetForegroundHandle?qaWidgetForegroundHandle:GetShellWindow();} inline bool fullscreen(){HWND w=qaWidgetForeground();')
if (!$header.Contains($redirect) -or !$src.Contains($startupLiteral)) { throw 'QA isolation could not be installed' }
[IO.File]::WriteAllText($win,$header)

$png = Join-Path $fixture 'profile.png'
$gif = Join-Path $fixture 'loop.gif'
[IO.File]::WriteAllBytes($png,[Convert]::FromBase64String('iVBORw0KGgoAAAANSUhEUgAAAAgAAAAICAIAAABLbSncAAAAFElEQVR4nGMUMgljwAaYsIoOWgkAf2wArPWKXc8AAAAASUVORK5CYII='))
[IO.File]::WriteAllBytes($gif,[Convert]::FromBase64String('R0lGODlhCAAIAIEAABI0VgAAAAAAAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQAFAAAACwAAAAACAAIAAAIDwABCBxIsKDBgwgTKkwYEAAh+QQBFAABACwAAAAACAAIAIH+3LoAAAAAAAAAAAAIDwABCBxIsKDBgwgTKkwYEAA7'))
$pngHash = (Get-FileHash -LiteralPath $png).Hash
$gifHash = (Get-FileHash -LiteralPath $gif).Hash
$ini = Join-Path $state 'settings.ini'
$snippetFile = Join-Path $state 'snippets.txt'
$qaA = Join-Path $fixture 'select-a.png'
$qaB = Join-Path $fixture 'select-b.txt'
$qaC = Join-Path $fixture 'select-c.txt'
Copy-Item -LiteralPath $png -Destination $qaA
Set-Content -LiteralPath $qaB -Value 'QA file B'
Set-Content -LiteralPath $qaC -Value 'QA file C'
@"
[DIsland]
layout=1
bottom=1
centeredPanels=1
navLabels=1
autoHide=0
closeOutside=0
panelHeight=550
widget0=1
widget0X=80
widget0Y=220
clockFontsAsked=1
profile=$png
musicGif=$gif
qaFileA=$qaA
qaFileB=$qaB
qaFileC=$qaC
"@ | Set-Content -LiteralPath $ini -Encoding Unicode

$previousDist = $env:DI_DIST
$previousRepo = $env:DISLAND_RELEASE_REPOSITORY
$env:DISLAND_RELEASE_REPOSITORY = 'fixture/disland'
$offerFlag = Join-Path $fixture 'offer-update'
# Only replace transport in the isolated build. Keep worker, resource extraction,
# version comparison, native notification and user choice on their production paths.
$helperPath = Join-Path $root 'src\release-update.ps1'
$helper = [IO.File]::ReadAllText($helperPath)
$offline = @'
function Read-Release([string]$endpoint) {
    if (!(Test-Path -LiteralPath '__OFFER__')) { return }
    return [pscustomobject]@{tag_name='v65535.0.0'; draft=$false; prerelease=$false; assets=@(
        [pscustomobject]@{name='DIsland.exe'; state='uploaded'; size=3; digest=('sha256:'+('a'*64));
            browser_download_url='https://github.com/fixture/disland/releases/download/v65535.0.0/DIsland.exe'}
    )}
}
function Receive-ReleaseData { throw 'QA must not contact a release server' }
'@
if(!$helper.Contains('if ($Mode) {')){throw 'Missing update transport fixture seam'}
[IO.File]::WriteAllText($helperPath,$helper.Replace('if ($Mode) {',$offline.Replace('__OFFER__',$offerFlag.Replace("'","''"))+"`r`n"+'if ($Mode) {'))
$promptTitle="DIsland update QA $id"
$dialogResource=Join-Path $root 'src\release-update.rc'
[IO.File]::WriteAllText($dialogResource,([IO.File]::ReadAllText($dialogResource)).Replace('CAPTION "DIsland update"',('CAPTION "'+$promptTitle+'"')))
$env:DI_DIST = 'dist'
try {
    & cmd.exe /d /c "`"$root\build.cmd`" /nopause"
    if ($LASTEXITCODE) { throw "QA build failed (see $root\build-log.txt)" }
} finally {
    $env:DISLAND_RELEASE_REPOSITORY = $previousRepo
    if ($null -eq $previousDist) { Remove-Item Env:DI_DIST -ErrorAction SilentlyContinue }
    else { $env:DI_DIST = $previousDist }
}

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class DiReleaseSmoke {
 [StructLayout(LayoutKind.Sequential)] public struct Rect { public int Left,Top,Right,Bottom; }
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string c,string t);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h,out Rect r);
 [DllImport("user32.dll",SetLastError=true)] public static extern bool PostMessage(IntPtr h,uint m,UIntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool IsWindow(IntPtr h);
 [DllImport("user32.dll",SetLastError=true)] public static extern IntPtr SendMessageTimeout(IntPtr h,uint m,UIntPtr w,IntPtr l,uint flags,uint timeout,out UIntPtr result);
 [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
 [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr a);
 [DllImport("user32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr CreateWindowExW(uint ex,string cls,string title,uint style,int x,int y,int w,int h,IntPtr p,IntPtr m,IntPtr i,IntPtr data);
 [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h,int command);
 [DllImport("user32.dll")] static extern int SetWindowLongW(IntPtr h,int index,int value);
 [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int tall,uint flags);
 [DllImport("user32.dll")] static extern IntPtr MonitorFromWindow(IntPtr h,uint flags);
 [DllImport("user32.dll")] static extern bool GetMonitorInfoW(IntPtr h,ref MonitorInfo i);
 [DllImport("user32.dll")] public static extern bool DestroyWindow(IntPtr h);
 [StructLayout(LayoutKind.Sequential)] struct MonitorInfo { public int Size; public Rect Bounds,Work; public uint Flags; }
 public static IntPtr FixtureWindow(IntPtr widget) {
  var monitor = MonitorFromWindow(widget,2);
  var info = new MonitorInfo { Size=Marshal.SizeOf(typeof(MonitorInfo)) };
  if (!GetMonitorInfoW(monitor,ref info)) throw new Exception("No fixture monitor");
  var h=CreateWindowExW(0x08000000,"STATIC","DIsland QA foreground",0x00CF0000,info.Work.Right-340,info.Work.Top+95,310,230,IntPtr.Zero,IntPtr.Zero,IntPtr.Zero,IntPtr.Zero);
  if(h==IntPtr.Zero) throw new System.ComponentModel.Win32Exception();
  ShowWindow(h,4); return h;
 }
 public static void SetFixtureMode(IntPtr h,int mode) {
  var info = new MonitorInfo { Size=Marshal.SizeOf(typeof(MonitorInfo)) };
  if (!GetMonitorInfoW(MonitorFromWindow(h,2),ref info)) throw new Exception("No fixture monitor");
  SetWindowLongW(h,-16,mode==1?unchecked((int)0x90000000):mode==2?unchecked((int)0x91000000):0x11CF0000);
  var r=info.Bounds; // Also covers monitor bounds in the framed/maximized fixture.
  if(!SetWindowPos(h,IntPtr.Zero,r.Left,r.Top,r.Right-r.Left,r.Bottom-r.Top,0x34)) throw new Exception("Could not size fixture window");
 }
 [DllImport("user32.dll")] public static extern int GetWindowLongW(IntPtr h,int index);
 [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
 public static Rect WorkArea(IntPtr h) {
  var monitor = MonitorFromWindow(h,2);
  var info = new MonitorInfo { Size=Marshal.SizeOf(typeof(MonitorInfo)) };
  if (!GetMonitorInfoW(monitor,ref info)) throw new Exception("No QA monitor");
  return info.Work;
 }
 public static int ExStyle(IntPtr h) { return GetWindowLongW(h,-20); }
 public static uint Dpi(IntPtr h) { return GetDpiForWindow(h); }
}
'@
[void][DiReleaseSmoke]::SetProcessDpiAwarenessContext([IntPtr](-4))
function Wait-For([scriptblock]$Predicate,[string]$Failure,[int]$TimeoutMs=4000) {
    $watch = [Diagnostics.Stopwatch]::StartNew()
    while ($watch.ElapsedMilliseconds -lt $TimeoutMs) {
        if (& $Predicate) { return }
        Start-Sleep -Milliseconds 40
    }
    throw $Failure
}
function Width-Of([IntPtr]$Window) {
    if($testCenteredOpening){return (Transfer-Qa $Window 56)}
    $r = New-Object DiReleaseSmoke+Rect
    if (![DiReleaseSmoke]::GetWindowRect($Window,[ref]$r)) { throw 'QA window has no rectangle' }
    $r.Right-$r.Left
}
function Read-AssetPath([string]$Key) {
    $content = $null
    for ($attempt = 0; $attempt -lt 20 -and $null -eq $content; $attempt++) {
        try {
            $stream = [IO.File]::Open($ini,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite)
            try { $reader = New-Object IO.StreamReader($stream); $content = $reader.ReadToEnd() } finally { $reader.Dispose(); $stream.Dispose() }
        } catch [IO.IOException] {
            if ($attempt -eq 19) { throw }
            Start-Sleep -Milliseconds 100
        }
    }
    $entry = ($content -split "`r?`n") | Where-Object { $_.StartsWith($Key + '=') } | Select-Object -First 1
    if (!$entry) { throw "Setting is missing: $Key" }
    $entry.Substring($Key.Length+1)
}
function Send-Qa([IntPtr]$Window,[uint32]$Message,[uint32]$WParam=0) {
    if (![DiReleaseSmoke]::PostMessage($Window,$Message,[UIntPtr]$WParam,[IntPtr]::Zero)) {
        throw "Could not send message to the QA window: $Message (Win32 $([Runtime.InteropServices.Marshal]::GetLastWin32Error()))"
    }
}
function Test-WidgetVisibility([IntPtr]$Main,[IntPtr]$Widget) {
    $foreground = [DiReleaseSmoke]::GetForegroundWindow()
    $other = [DiReleaseSmoke]::FixtureWindow($Widget)
    try {
        [void][DiReleaseSmoke]::PostMessage($Main,0x802B,[UIntPtr]::new([uint64]$other.ToInt64()),[IntPtr]::Zero)
        Start-Sleep -Milliseconds 500 # Allow the old three-poll foreground rule to run.
        if (![DiReleaseSmoke]::IsWindowVisible($Widget)) { throw 'Ordinary foreground window hid the desktop widget' }
        [DiReleaseSmoke]::SetFixtureMode($other,0)
        Start-Sleep -Milliseconds 300
        if (![DiReleaseSmoke]::IsWindowVisible($Widget)) { throw 'Maximized framed window hid the desktop widget' }
        [DiReleaseSmoke]::SetFixtureMode($other,2)
        Start-Sleep -Milliseconds 300
        if (![DiReleaseSmoke]::IsWindowVisible($Widget)) { throw 'Maximized borderless window hid the desktop widget' }
        [DiReleaseSmoke]::SetFixtureMode($other,1)
        Wait-For { ![DiReleaseSmoke]::IsWindowVisible($Widget) } 'Fullscreen on this monitor did not hide the widget'
    } finally {
        Send-Qa $Main 0x802B
        [void][DiReleaseSmoke]::DestroyWindow($other)
    }
    Wait-For { [DiReleaseSmoke]::IsWindowVisible($Widget) } 'Widget did not return after fullscreen'
    if ([DiReleaseSmoke]::GetForegroundWindow() -ne $foreground) { throw 'Widget or fixture stole focus' }
    'Widget visibility passed: ordinary and maximized visible, same-monitor fullscreen hidden, restored without activation.'
}
function Test-Snippets([IntPtr]$Main,[string]$File) {
    if ((Transfer-Qa $Main 21) -ne 0) { throw 'A snippet write unexpectedly succeeded over a directory' }
    if ((Transfer-Qa $Main 23) -ne 0) { throw 'A failed snippet write changed the list' }
    if (Test-Path -LiteralPath ($File+'.tmp')) { throw 'A failed snippet write left a temporary file' }
    Remove-Item -LiteralPath $File -Force
    if ((Transfer-Qa $Main 21) -ne 1) { throw 'The first snippet did not save' }
    if ((Transfer-Qa $Main 22) -ne 2) { throw 'The second snippet did not save' }
    if ((Transfer-Qa $Main 26) -ne 3) { throw 'Snippet text did not round-trip in memory' }
    if ((Transfer-Qa $Main 27) -ne 1) { throw 'Quick Actions did not expose exactly one matching snippet action' }
    $stream = [IO.File]::Open($File,'Open','Read','Read')
    try {
        if ((Transfer-Qa $Main 24 0) -ne 2) { throw 'A failed snippet removal changed the list' }
        if ((Transfer-Qa $Main 26) -ne 3) { throw 'A failed snippet removal changed the entries' }
    } finally { $stream.Dispose() }
    if ((Transfer-Qa $Main 24 0) -ne 1) { throw 'Snippet removal did not persist' }
    if ((Transfer-Qa $Main 26) -ne 4) { throw 'The removed snippet was not available for Undo' }
    if ((Transfer-Qa $Main 25) -ne 2) { throw 'Snippet Undo did not restore the list' }
    if ((Transfer-Qa $Main 26) -ne 3) { throw 'Snippet Undo restored the wrong entry or left Undo armed' }
    $content = [IO.File]::ReadAllText($File,[Text.Encoding]::UTF8)
    if ($content -notmatch 'QA snippet\tCoffee') { throw 'Snippet file did not use the expected escaped record format' }
    if ($content -notmatch 'Second\tValue\\twith tab') { throw 'Snippet file did not escape a tab' }
    if (!$content.Contains([string][char]0x2615)) { throw 'Snippet file lost non-ASCII text' }
    'Snippets passed: failed writes are clean, failed removal keeps entries, Undo restores order, and Quick Actions expose only names.'
}
function Test-WidgetPlacement([IntPtr]$Main,[IntPtr]$Widget,[string]$GuideClass) {
    $work = [DiReleaseSmoke]::WorkArea($Widget)
    $dpi = [DiReleaseSmoke]::Dpi($Widget)
    if ($dpi -eq 0) { $dpi = 96 }
    $margin = [int][Math]::Round(8*$dpi/96)
    $null = Transfer-Qa $Main 29 4
    Start-Sleep -Milliseconds 120
    $r = New-Object DiReleaseSmoke+Rect
    if (![DiReleaseSmoke]::GetWindowRect($Widget,[ref]$r)) { throw 'Center preset did not move the widget' }
    $centerX = [int](($work.Left+$work.Right)/2)
    $centerY = [int](($work.Top+$work.Bottom)/2)
    if ([Math]::Abs([int](($r.Left+$r.Right)/2)-$centerX) -gt 2 -or [Math]::Abs([int](($r.Top+$r.Bottom)/2)-$centerY) -gt 2) {
        throw "Center preset was off: $($r.Left),$($r.Top),$($r.Right),$($r.Bottom) vs work $($work.Left),$($work.Top),$($work.Right),$($work.Bottom)"
    }
    $null = Transfer-Qa $Main 29 8
    Start-Sleep -Milliseconds 120
    if (![DiReleaseSmoke]::GetWindowRect($Widget,[ref]$r)) { throw 'Bottom-right preset did not move the widget' }
    if ($r.Right -ne ($work.Right-$margin) -or $r.Bottom -ne ($work.Bottom-$margin)) {
        throw "Bottom-right preset was off: $($r.Right),$($r.Bottom) vs work $($work.Right),$($work.Bottom) margin $margin"
    }
    $script:expectedWidgetX = $r.Left
    $script:expectedWidgetY = $r.Top
    $foreground = [DiReleaseSmoke]::GetForegroundWindow()
    if ((Transfer-Qa $Main 33) -ne 1) { throw 'WM_MOVING did not snap the widget and guide to the work-area edge' }
    $guide = [DiReleaseSmoke]::FindWindow($GuideClass,'')
    if ($guide -eq [IntPtr]::Zero) { throw 'Snap guide window was not created' }
    if (![DiReleaseSmoke]::IsWindowVisible($guide)) { throw 'Snap guide window was hidden immediately' }
    $required = 0x80000 -bor 0x20 -bor 0x80 -bor 0x08000000
    if (([DiReleaseSmoke]::ExStyle($guide) -band $required) -ne $required) { throw 'Snap guide is not layered, click-through, tool, and no-activate' }
    if ([DiReleaseSmoke]::GetForegroundWindow() -ne $foreground) { throw 'Snap guides stole focus' }
    $null = Transfer-Qa $Main 32
    Wait-For { ![DiReleaseSmoke]::IsWindowVisible($guide) } 'Snap guides did not hide'
    'Widget placement passed: center and bottom-right presets, click-through no-activate guide overlay.'
}
function Transfer-Qa([IntPtr]$Main,[uint32]$Command,[int]$Arg=0) {
    $value = [UIntPtr]::Zero
    if ([DiReleaseSmoke]::SendMessageTimeout($Main,0x802C,[UIntPtr]$Command,[IntPtr]$Arg,2,2000,[ref]$value) -eq [IntPtr]::Zero) {
        throw "Transfer QA command failed: $Command"
    }
    $raw = $value.ToUInt64()
    if ($raw -eq [UInt64]::MaxValue) { return -1 } # LRESULT -1 sentinel
    [int]$raw
}
function Mouse-Qa([IntPtr]$Main,[uint32]$Message,[int]$Position,[uint32]$Buttons=0) {
    if (![DiReleaseSmoke]::PostMessage($Main,$Message,[UIntPtr]$Buttons,[IntPtr]$Position)) {
        throw "Could not send QA mouse message $Message"
    }
}
function Next-FooterWheel([IntPtr]$Main) {
    $r = New-Object DiReleaseSmoke+Rect
    [void][DiReleaseSmoke]::GetWindowRect($Main,[ref]$r)
    $footer = Transfer-Qa $Main 37
    $screen = (($r.Left+($footer -band 0xffff)) -band 0xffff) -bor ((($r.Top+($footer -shr 16)) -band 0xffff) -shl 16)
    Mouse-Qa $Main 0x020A $screen ([uint32]4287102976) # -120 in the high word.
}
function Test-CenteredOpening([IntPtr]$Main) {
    $null = Transfer-Qa $Main 54
    $idle = New-Object DiReleaseSmoke+Rect
    if (![DiReleaseSmoke]::GetWindowRect($Main,[ref]$idle)) { throw 'No collapsed notch' }
    $point = Transfer-Qa $Main 55
    $idleWidth = Transfer-Qa $Main 56
    Mouse-Qa $Main 0x0201 $point 1
    Mouse-Qa $Main 0x0202 $point
    Wait-For { (Transfer-Qa $Main 35) -eq 1 } 'Centered opening did not settle after clicking the notch'
    $openingTrace = Transfer-Qa $Main 53
    if (!($openingTrace -band 1)) { throw 'Did not observe a frame with the outgoing notch and incoming footer' }
    if ($openingTrace -band 2) { throw 'Opening footer clipped the still-fading bottom notch' }
    if ($openingTrace -band 4) { throw 'Centered opening moved or resized the visible composition host before the new frame was presented' }
    Send-Qa $Main 0x0100 27
    Wait-For { (Transfer-Qa $Main 56) -eq $idleWidth } 'Centered opening check did not return to the notch'
    'Centered opening passed: the outgoing notch fades without being clipped by the new footer.'
}
function Test-MusicIslands([IntPtr]$Main) {
    if((Transfer-Qa $Main 64) -ne 1){throw 'A late or incomplete second-track thumbnail did not recover'}
    $null=Transfer-Qa $Main 57 1
    Wait-For { (Transfer-Qa $Main 65) -and (Transfer-Qa $Main 56) -ge 300 } 'Music notch did not finish drawing its compact controls'
    $width=Transfer-Qa $Main 56
    $null=Transfer-Qa $Main 63
    Wait-For { ((Transfer-Qa $Main 59) -band 1) -ne 0 -and (Transfer-Qa $Main 56) -eq $width } 'Wheel did not switch to the same-width spectrum'
    Mouse-Qa $Main 0x0201 (Transfer-Qa $Main 55) 1
    Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 55)
    Wait-For { (Transfer-Qa $Main 61) -eq 1 } 'Spectrum did not seek'
    $null=Transfer-Qa $Main 58 1
    Start-Sleep -Milliseconds 350
    if((Transfer-Qa $Main 59) -band 2){throw 'Hover opened too early'}
    Wait-For { ((Transfer-Qa $Main 59) -band 6) -eq 6 -and (Transfer-Qa $Main 66) -ne 0 } 'Hover did not open mini-player'
    Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 66)
    $null=Transfer-Qa $Main 58 0
    Start-Sleep -Milliseconds 850
    if(!((Transfer-Qa $Main 59) -band 8) -or (Transfer-Qa $Main 61) -ne 1){throw 'Lyrics button sought, or Karaoke closed on leave'}
    if(!(Transfer-Qa $Main 62 1)){throw "Karaoke wheel escaped the viewport"}
    Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 60)
    Wait-For { (Transfer-Qa $Main 61) -eq 2 } 'Karaoke line did not seek'
    $null=Transfer-Qa $Main 58 1
    Send-Qa $Main 0x0100 27
    Wait-For { ((Transfer-Qa $Main 59) -band 14) -eq 6 } 'Escape did not restore the hover-opened Music player'
    $null=Transfer-Qa $Main 58 0
    Wait-For { ((Transfer-Qa $Main 59) -band 2) -eq 0 } 'Music player did not collapse after leaving'
    $null=Transfer-Qa $Main 57 0
    'Music passed: compact wheel and seek, hover delay and leave, lyric browsing, mini-player Lyrics without seeking, Karaoke seek and Escape.'
}
function Test-ReleasePrompt([IntPtr]$Main) {
    $null=Transfer-Qa $Main 34 -1
    $null=Transfer-Qa $Main 34 6
    Wait-For { (Transfer-Qa $Main 86) -ne 0 } 'The standalone Settings window did not open'
    $settingsWindow=[IntPtr](Transfer-Qa $Main 86)
    Wait-For { (Transfer-Qa $Main 42 19) -ne 0 } 'Updates category is missing'
    Mouse-Qa $settingsWindow 0x0202 (Transfer-Qa $Main 42 19)
    Wait-For { (Transfer-Qa $Main 42 20) -ne 0 } 'Check for updates button is missing'
    [IO.File]::WriteAllText($offerFlag,'offer')
    try {
        Mouse-Qa $settingsWindow 0x0202 (Transfer-Qa $Main 42 20)
        Wait-For { [DiReleaseSmoke]::FindWindow('DIslandChoice','DIsland update') -ne [IntPtr]::Zero } 'No update notification from the embedded helper' 15000
        $prompt=[DiReleaseSmoke]::FindWindow('DIslandChoice','DIsland update')
        Send-Qa $prompt 0x0100 13 # WM_KEYDOWN / VK_RETURN selects Later.
        Wait-For { (Transfer-Qa $Main 42 121) -eq 1 } 'Later did not defer the offer'
    } finally { Remove-Item -LiteralPath $offerFlag }
    Send-Qa $settingsWindow 0x0100 27
    'Update notification passed: manual check, tagged release prompt, and Later, without network access.'
}
function Test-SettingsPolish([IntPtr]$Main) {
    $issues = @()
    $null = Transfer-Qa $Main 34 -1
    $null = Transfer-Qa $Main 34 6
    Wait-For { (Transfer-Qa $Main 86) -ne 0 -and (Transfer-Qa $Main 42 100) -eq 1 } 'Standalone Settings did not render'
    $settingsWindow=[IntPtr](Transfer-Qa $Main 86)
    if ($settingsWindow -eq $Main) { throw 'Settings reused the notch window' }
    if ((Transfer-Qa $Main 42 100) -ne 1 -or (Transfer-Qa $Main 42 117) -ne 1 -or (Transfer-Qa $Main 42 118) -ne 1 -or
        (Transfer-Qa $Main 42 101) -ne 0 -or (Transfer-Qa $Main 42 116) -ne 0) { $issues += 'Missing tone or glass option, or a retired material is still present' }
    if ((Transfer-Qa $Main 42 105) -ne 1 -or (Transfer-Qa $Main 42 104) -ne 1 -or
        (Transfer-Qa $Main 42 102) -ne 1 -or (Transfer-Qa $Main 42 112) -ne 1 -or (Transfer-Qa $Main 42 113) -ne 1 -or
        (Transfer-Qa $Main 42 106) -ne 0 -or (Transfer-Qa $Main 42 107) -ne 0) { $issues += 'Settings categories still contain Profile/Capture or lack Appearance/Shortcuts' }
    foreach($label in 123..128){
        if((Transfer-Qa $Main 42 $label) -ne 1){ $issues += "Missing wallpaper style $label" }
    }
    Mouse-Qa $settingsWindow 0x0202 (Transfer-Qa $Main 42 25)
    Wait-For { (Transfer-Qa $Main 47) -eq 7 } 'Neobrutalism style did not apply'
    Mouse-Qa $settingsWindow 0x0202 (Transfer-Qa $Main 42 0)
    Wait-For { (Transfer-Qa $Main 93) -eq 1 -and (Transfer-Qa $Main 47) -eq 7 } 'Light mode replaced the selected style'
    Mouse-Qa $settingsWindow 0x0202 (Transfer-Qa $Main 42 2)
    $hasPlacement = $true
    try { Wait-For { (Transfer-Qa $Main 42 3) -ne 0 } 'Missing centered panel toggle' }
    catch { $hasPlacement = $false; $issues += $_.Exception.Message }
    if ($hasPlacement) {
        Mouse-Qa $settingsWindow 0x0202 (Transfer-Qa $Main 42 3)
        Wait-For { (Read-AssetPath centeredPanels) -eq '0' } 'Separately opened Layout did not save panel placement'
        Send-Qa $settingsWindow 0x0100 27
        $null = Transfer-Qa $Main 34 0
        Wait-For { (Transfer-Qa $Main 43) -eq 3 } 'Center off did not restore the bottom edge'
        $null = Transfer-Qa $Main 44 0
        Wait-For { (Transfer-Qa $Main 43) -eq 2 } 'Edge panel did not move to the top'
        $null = Transfer-Qa $Main 34 -2
        $null = Transfer-Qa $Main 34 6
        Wait-For { (Transfer-Qa $Main 86) -ne 0 -and (Transfer-Qa $Main 42 3) -ne 0 } 'Layout did not reopen'
        Mouse-Qa $settingsWindow 0x0202 (Transfer-Qa $Main 42 3)
        Wait-For { (Read-AssetPath centeredPanels) -eq '1' } 'Center on did not save panel placement'
        $null = Transfer-Qa $Main 44 1
        $null = Transfer-Qa $Main 34 -1
    }
    Send-Qa $settingsWindow 0x0100 27
    $null = Transfer-Qa $Main 34 8
    Wait-For { (Transfer-Qa $Main 43) -eq 1 } 'Controls did not open'
    if ((Transfer-Qa $Main 42 8) -eq 0) { $issues += 'Recorder setup is missing from Controls' }
    else {
        Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 42 8)
        Wait-For { (Transfer-Qa $Main 42 109) -eq 1 -and (Transfer-Qa $Main 42 110) -eq 1 } 'Recorder setup did not expose FFmpeg and output folder'
        if ((Transfer-Qa $Main 42 115) -ne 1) { $issues += 'Recorder setup lost its custom frame-rate control' }
    }
    $null = Transfer-Qa $Main 34 11
    Wait-For { (Transfer-Qa $Main 43) -eq 1 } 'Clipboard did not open for keyboard check'
    Send-Qa $Main 0x0100 39
    if ((Transfer-Qa $Main 7) -ne 13) { $issues += 'Right did not reach Apps from combined Shelf' }
    else {
        Wait-For { (Transfer-Qa $Main 43) -eq 1 } 'Shelf did not settle'
        Send-Qa $Main 0x0100 37
        Wait-For { (Transfer-Qa $Main 7) -eq 12 } 'Left did not return to combined Shelf'
    }
    Wait-For { (Transfer-Qa $Main 43) -eq 1 } 'Clipboard did not settle for queued arrows'
    if ((Transfer-Qa $Main 7) -eq 12) {
        $null = Transfer-Qa $Main 52
        try { Wait-For { (Transfer-Qa $Main 7) -eq 3 -and (Transfer-Qa $Main 43) -eq 1 } 'Rapid arrows dropped a tab step' }
        catch { $issues += $_.Exception.Message }
    }
    $null = Transfer-Qa $Main 34 -1
    $null = Transfer-Qa $Main 34 1
    Wait-For { (Transfer-Qa $Main 43) -eq 1 } 'Music did not open'
    Send-Qa $Main 0x0100 40
    if ((Transfer-Qa $Main 46) -eq 0) { $issues += 'Down did not focus a usable control' }
    Send-Qa $Main 0x0100 32
    Mouse-Qa $Main 0x0100 0x40000001 32 # Key-repeat flag in LPARAM.
    if ((Transfer-Qa $Main 45) -ne 1) { $issues += 'Space did not dispatch exactly one playback toggle' }
    Send-Qa $Main 0x0312 10
    Wait-For { (Transfer-Qa $Main 17) -eq 1 } 'Quick Actions did not open over Music'
    Send-Qa $Main 0x0100 32
    if ((Transfer-Qa $Main 45) -gt 1) { $issues += 'Quick Actions let Space reach playback' }
    Send-Qa $Main 0x0100 27
    Wait-For { (Transfer-Qa $Main 48) -ge 0 } 'Music did not return from Quick Actions'
    if ((Transfer-Qa $Main 48) -ne 0) { $issues += 'Settings is still visible in the Music footer' }
    $null = Transfer-Qa $Main 34 0
    Wait-For { (Transfer-Qa $Main 87) -ne 0 } 'Dashboard header Settings target is missing'
    Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 87)
    Wait-For { (Transfer-Qa $Main 86) -ne 0 } 'Dashboard header did not open Settings'
    Send-Qa $settingsWindow 0x0100 27
    $null = Transfer-Qa $Main 34 4
    Wait-For { (Transfer-Qa $Main 43) -eq 1 } 'Widgets did not settle before wrap'
    Send-Qa $Main 0x0100 39
    if ((Transfer-Qa $Main 7) -eq 0) {
        Wait-For { (Transfer-Qa $Main 49) -ne 0 } 'Profile did not settle after keyboard wrap'
        Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 49)
        Wait-For { (Transfer-Qa $Main 49 2) -ne 0 } "Avatar did not reveal personalization"
        Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 49 2)
        Wait-For { (Transfer-Qa $Main 42 114) -eq 1 } 'Profile editor is missing from personalization'
        Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 49 1)
        Wait-For { (Transfer-Qa $Main 50) -eq 1 } 'Profile editor field did not gain focus'
        Send-Qa $Main 0x0100 39
        Send-Qa $Main 0x0100 32
        if ((Transfer-Qa $Main 50) -ne 1 -or (Transfer-Qa $Main 45) -ne 1) { $issues += 'Editor arrow or Space escaped into panel actions' }
        Send-Qa $Main 0x0100 27 # Cancel the editor.
    } else { $issues += 'Right did not wrap from Widgets to Dashboard' }
    $null = Transfer-Qa $Main 34 3
    Wait-For { (Transfer-Qa $Main 43) -eq 1 } 'Wallpaper gallery did not open'
    Send-Qa $Main 0x0100 39
    if ((Transfer-Qa $Main 7) -ne 3) { $issues += 'Arrow in Wallpaper skipped to another panel' }
    Send-Qa $Main 0x0100 40
    Send-Qa $Main 0x0100 13
    try { Wait-For { (Transfer-Qa $Main 7) -eq 12 } 'Enter in Wallpaper ignored the focused Shelf tab' }
    catch { $issues += $_.Exception.Message }
    $null = Transfer-Qa $Main 34 6
    Wait-For { (Transfer-Qa $Main 86) -ne 0 } 'Settings did not reopen'
    Send-Qa $settingsWindow 0x0100 27
    Wait-For { (Transfer-Qa $Main 86) -eq 0 } 'Escape did not close standalone Settings'
    if ($issues.Count) { throw ($issues -join '; ') }
    'Settings polish passed: unique materials, centered/edge placement, recorder setup, and keyboard routing.'
}
function Test-CenteredNavigation([IntPtr]$Main) {
    $issues = @()
    $idle = New-Object DiReleaseSmoke+Rect
    [void][DiReleaseSmoke]::GetWindowRect($Main,[ref]$idle)
    $idleWidth = Width-Of $Main
    $idleCenter = Transfer-Qa $Main 55
    $null = Transfer-Qa $Main 34 -2
    $null = Transfer-Qa $Main 34 8
    Wait-For { (Transfer-Qa $Main 35) -eq 1 } 'Controls did not center its panel and hit area'

    $middle = Transfer-Qa $Main 36 2
    $footer = Transfer-Qa $Main 37
    if (($middle -shr 16) -lt ($footer -shr 16)-10 -or
        [Math]::Abs(($middle -band 0xffff)-($footer -band 0xffff)) -gt 2) {
        throw 'Selected tab hit is not at the bottom center'
    }
    Mouse-Qa $Main 0x0202 $middle
    if ((Transfer-Qa $Main 7) -ne 8) { throw 'Center tab on Controls did not select Controls' }
    Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 36 3)
    Wait-For { (Transfer-Qa $Main 7) -eq 12 -and (Transfer-Qa $Main 35) -eq 1 } 'Clicking the tab after Clipboard did not open Shelf'
    if ((Transfer-Qa $Main 40) -ne 1) { $issues += 'Compact Shelf has no search toolbar' }
    Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 36 5)
    Wait-For { (Transfer-Qa $Main 7) -eq 13 -and (Transfer-Qa $Main 35) -eq 1 } 'Footer chevron did not advance from Shelf to Apps'
    if ((Transfer-Qa $Main 39) -ne 13) { $issues += 'Wheel outside the visible panel changed tabs' }
    if ((Transfer-Qa $Main 7) -ne 13) {
        $null = Transfer-Qa $Main 34 13
        Wait-For { (Transfer-Qa $Main 35) -eq 1 } 'Apps did not reopen'
    }
    Next-FooterWheel $Main
    Wait-For { (Transfer-Qa $Main 7) -eq 3 -and (Transfer-Qa $Main 35) -eq 1 } 'Footer wheel did not advance from Apps to Wallpapers'
    if ((Transfer-Qa $Main 41) -ne 1) { $issues += 'Compact wallpaper gallery clipped video controls without scrolling' }
    Send-Qa $Main 0x0100 27
    Wait-For { (Transfer-Qa $Main 7) -eq 13 -and (Transfer-Qa $Main 35) -eq 1 } 'Escape from Wallpapers did not return to Apps'
    Next-FooterWheel $Main
    Wait-For { (Transfer-Qa $Main 7) -eq 3 -and (Transfer-Qa $Main 35) -eq 1 } 'Footer wheel did not reopen Wallpapers'
    Next-FooterWheel $Main
    Wait-For { (Transfer-Qa $Main 7) -eq 4 -and (Transfer-Qa $Main 35) -eq 1 } 'Wallpaper footer was routed to the gallery'
    Send-Qa $Main 0x0100 27
    $r = New-Object DiReleaseSmoke+Rect
    Wait-For {
        [void][DiReleaseSmoke]::GetWindowRect($Main,[ref]$r)
        (Width-Of $Main) -eq $idleWidth -and (Transfer-Qa $Main 55) -eq $idleCenter -and
            $r.Left -eq $idle.Left -and $r.Top -eq $idle.Top -and $r.Right -eq $idle.Right -and $r.Bottom -eq $idle.Bottom
    } 'Escape did not restore the collapsed notch bounds'

    $null = Transfer-Qa $Main 34 -1
    $null = Transfer-Qa $Main 34 -3
    $null = Transfer-Qa $Main 34 4
    Wait-For { (Transfer-Qa $Main 35) -eq 1 } 'Widgets did not center with animations off'
    Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 36 3)
    Wait-For { (Transfer-Qa $Main 7) -eq 0 -and (Transfer-Qa $Main 35) -eq 1 } 'Next tab did not wrap to Home with animations off'
    Send-Qa $Main 0x0312 10
    Wait-For { (Transfer-Qa $Main 17) -eq 1 } 'Quick Actions did not open'
    foreach ($ch in 'Open panel: Apps'.ToCharArray()) { Send-Qa $Main 0x0102 ([uint32]$ch) }
    Send-Qa $Main 0x0100 13
    Wait-For { (Transfer-Qa $Main 7) -eq 13 -and (Transfer-Qa $Main 35) -eq 1 } 'Quick Actions did not open the centered Apps panel'
    Mouse-Qa $Main 0x0202 (Transfer-Qa $Main 36 2)
    if ((Transfer-Qa $Main 7) -ne 13) { throw 'Quick Actions did not center the Apps tab' }
    if ((Transfer-Qa $Main 38) -ne 12) { $issues += 'Click while navigating used a stale hit' }
    Send-Qa $Main 0x0100 27
    Wait-For { (Width-Of $Main) -eq $idleWidth } 'Notch did not collapse with animations off'
    if ($issues.Count) { throw ($issues -join '; ') }
    'Centered navigation passed: Clipboard through Apps, footer clicks and wheel, wrap, Quick Actions, and collapsed edge restored.'
}
function Test-FileSelection([IntPtr]$Main) {
    if ((Transfer-Qa $Main 1) -ne 1) { throw 'Could not seed QA file lists' }
    $null = Transfer-Qa $Main 80 0 # Shelf
    if ($testPolish) {
        $null = Transfer-Qa $Main 14
        Wait-For { (Transfer-Qa $Main 15) -eq 1 } 'Shelf search did not narrow the results to 1 file'
        $null = Transfer-Qa $Main 14 1
        Wait-For { (Transfer-Qa $Main 15) -eq 3 } 'Clearing the Shelf search did not restore its rows'
        $null = Transfer-Qa $Main 83 1 # Shelf / Images
        Wait-For { (Transfer-Qa $Main 15) -eq 1 } 'Shelf Images filter did not narrow the results'
        $null = Transfer-Qa $Main 80 1 # Clipboard
        Wait-For { (Transfer-Qa $Main 15) -eq 3 } 'Clipboard inherited the Shelf type filter'
        $null = Transfer-Qa $Main 83 2 # Clipboard / Images hides file rows
        Wait-For { (Transfer-Qa $Main 15) -eq 0 } 'Clipboard Images filter kept file rows'
        $null = Transfer-Qa $Main 83 -1
        Wait-For { (Transfer-Qa $Main 15) -eq 3 } 'Reset Clipboard filter did not restore its rows'
        $null = Transfer-Qa $Main 80 0
        Wait-For { (Transfer-Qa $Main 15) -eq 1 } 'Reset Clipboard filter changed the Shelf filter'
        $null = Transfer-Qa $Main 83 -1
        Wait-For { (Transfer-Qa $Main 15) -eq 3 } 'Reset Shelf filter did not restore its rows'
    }
    Wait-For { (Transfer-Qa $Main 2 2) -ne 0 } 'Shelf file hit targets did not render'
    if ((Transfer-Qa $Main 11 0) -ne 1) { throw 'Could not focus checkbox' }
    Send-Qa $Main 0x0100 32
    Wait-For { (Transfer-Qa $Main 4) -eq 1 } 'Space did not check focused row'
    Start-Sleep -Milliseconds 120
    Send-Qa $Main 0x0100 32
    Wait-For { (Transfer-Qa $Main 4) -eq 0 } 'Second Space did not uncheck focused row'
    if ((Transfer-Qa $Main 10) -ne 3) { throw 'Keyboard focus shifted to Remove selected' }
    $edge = Transfer-Qa $Main 12 0
    Mouse-Qa $Main 0x0201 $edge 1
    Mouse-Qa $Main 0x0202 ($edge-4)
    Start-Sleep -Milliseconds 120
    Wait-For { (Transfer-Qa $Main 4) -eq 1 } 'Row body press did not select the row'
    $first = Transfer-Qa $Main 2 0
    $third = Transfer-Qa $Main 85
    Mouse-Qa $Main 0x0201 $first 1
    Mouse-Qa $Main 0x0202 $first
    Wait-For { (Transfer-Qa $Main 4) -eq 0 } 'Round checkbox did not clear the selection'
    Mouse-Qa $Main 0x0201 $first 1
    Mouse-Qa $Main 0x0202 $first
    Wait-For { (Transfer-Qa $Main 4) -eq 1 } 'Round checkbox did not toggle'
    Mouse-Qa $Main 0x0201 $first 1
    Mouse-Qa $Main 0x0200 $third 1
    Send-Qa $Main 0x0100 27
    Mouse-Qa $Main 0x0202 $third
    Wait-For { (Transfer-Qa $Main 4) -eq 1 } 'Escape did not preserve the prior selection'
    Mouse-Qa $Main 0x0201 $first 1
    Mouse-Qa $Main 0x0200 $third 1
    Mouse-Qa $Main 0x0202 $third
    Wait-For { (Transfer-Qa $Main 4) -eq 3 } 'Marquee did not select all three Shelf files in the mixed grid'
    if ((Transfer-Qa $Main 84) -ne 1) { throw 'A mixed Shelf hit target escaped its grid or referenced a stale row' }
    if ($testSettings) { Test-TransferCopy $Main 3 }
    $row = Transfer-Qa $Main 3 0
    Mouse-Qa $Main 0x0201 $row 1
    Mouse-Qa $Main 0x0200 ($row+18) 1
    Wait-For { (Transfer-Qa $Main 5) -eq 0x10003 } 'Shelf did not hide while preparing the three-file drag'
    Wait-For { [DiReleaseSmoke]::IsWindowVisible($Main) -and (Transfer-Qa $Main 7) -eq 12 -and (Transfer-Qa $Main 4) -eq 3 } 'Canceled drag did not restore Shelf and selection'
    $null = Transfer-Qa $Main 9
    if ((Transfer-Qa $Main 10) -ne 0) { throw 'Remove selected did not clear the three Shelf entries' }
    if($testPolish) {
        $null = Transfer-Qa $Main 16
        if ((Transfer-Qa $Main 10) -ne 3) { throw 'Undo did not restore Shelf entries' }
    }
    $null = Transfer-Qa $Main 8
    Wait-For { (Transfer-Qa $Main 7) -eq 12 } 'Legacy Clipboard did not open Shelf'
    $null = Transfer-Qa $Main 80 1 # Clipboard
    Wait-For { (Transfer-Qa $Main 2 0) -ne 0 } 'Legacy Clipboard did not expose Clipboard files in the mixed Shelf grid'
    Wait-For { (Transfer-Qa $Main 84) -eq 1 } 'Clipboard hit targets escaped the mixed Shelf grid'
    if ($testPolish) {
        $null = Transfer-Qa $Main 14
        Wait-For { (Transfer-Qa $Main 15) -eq 1 -and (Transfer-Qa $Main 15 1) -eq 3 } 'Clipboard search affected Shelf rows'
        $null = Transfer-Qa $Main 14 1
        Wait-For { (Transfer-Qa $Main 2 0) -ne 0 } 'Clipboard search did not restore rows'
    }
    $first = Transfer-Qa $Main 2 0
    Mouse-Qa $Main 0x0201 $first 1
    Mouse-Qa $Main 0x0202 $first
    Wait-For { (Transfer-Qa $Main 4) -eq 1 } 'Clipboard checkbox did not toggle'
    if ((Transfer-Qa $Main 80 0) -ne 1 -or (Transfer-Qa $Main 4) -ne 0) { throw 'Shelf inherited the Clipboard selection' }
    $null = Transfer-Qa $Main 80 1
    Wait-For { (Transfer-Qa $Main 4) -eq 1 } 'Clipboard selection was lost when switching sections'
    if ($testSettings) { Test-TransferCopy $Main 1 }
    $null = Transfer-Qa $Main 9
    if ((Transfer-Qa $Main 10) -ne 2) { throw 'Removing one Clipboard file lost the rest of the batch' }
    if($testPolish) {
        $null = Transfer-Qa $Main 16
        if ((Transfer-Qa $Main 10) -ne 3) { throw 'Undo did not restore Clipboard file without displacing the others' }
        if ((Transfer-Qa $Main 15 1) -ne 3) { throw 'Clipboard operations changed the Shelf list' }
    }
    if (!(Test-Path -LiteralPath $qaA) -or !(Test-Path -LiteralPath $qaB) -or !(Test-Path -LiteralPath $qaC)) {
        throw 'Removing entries deleted a fixture file'
    }
    $null = Transfer-Qa $Main 6 1
    Wait-For { (Transfer-Qa $Main 3 0) -ne 0 } 'Clipboard rows did not redraw after removal'
    $row = Transfer-Qa $Main 3 0
    Mouse-Qa $Main 0x0201 $row 1
    Mouse-Qa $Main 0x0200 ($row+18) 1
    try {
        Wait-For { (Transfer-Qa $Main 5) -eq 0x10001 -and (Transfer-Qa $Main 7) -eq 0 } 'Successful Clipboard drop did not leave the panel collapsed'
    } catch {
        throw "Clipboard drop result $(Transfer-Qa $Main 5), final page $(Transfer-Qa $Main 7): $_"
    }
    'File UI passed: checkbox, box selection in the mixed grid, Escape, entry-only removal, and hide/restore around a simulated native drop.'
}
function Test-TransferCopy([IntPtr]$Main, [int]$Count) {
    Wait-For { (Transfer-Qa $Main 81) -ne 0 } 'Selected-file Copy button was not visible'
    $button = Transfer-Qa $Main 81
    Mouse-Qa $Main 0x0201 $button 1
    Mouse-Qa $Main 0x0202 $button
    Wait-For { (Transfer-Qa $Main 82) -eq $Count } 'Copy did not send the selected files from the active section'
}
$binary = Join-Path $root 'dist\DIsland.exe'
New-Item -ItemType Directory -Path $snippetFile | Out-Null
try {
    $proc = Start-Process $binary -PassThru
    Wait-For { [DiReleaseSmoke]::FindWindow($className,$title) -ne [IntPtr]::Zero } 'QA app did not start'
    $h = [DiReleaseSmoke]::FindWindow($className,$title)
    Wait-For { [DiReleaseSmoke]::IsWindowVisible($h) } 'Default QA notch should be visible'
    Wait-For { [DiReleaseSmoke]::FindWindow($widgetClass,'Clock') -ne [IntPtr]::Zero } 'QA widget did not start'
    $widget = [DiReleaseSmoke]::FindWindow($widgetClass,'Clock')
    Wait-For { [DiReleaseSmoke]::IsWindowVisible($widget) } 'QA widget did not start visible'
    Test-WidgetVisibility $h $widget
    if ($testCustomize) {
        Test-Snippets $h $snippetFile
        Test-WidgetPlacement $h $widget $guideClass
    }
    if (Test-Path -LiteralPath (Join-Path $startup 'DIsland.lnk')) { throw 'Startup shortcut was created without consent' }
    $profile = Read-AssetPath profile
    $music = Read-AssetPath musicGif
    $prefix = (Join-Path $state 'assets')+'\'
    if (!$profile.StartsWith($prefix) -or !$music.StartsWith($prefix)) { throw 'Files were not copied into private assets' }
    if ((Get-FileHash -LiteralPath $profile).Hash -ne $pngHash -or (Get-FileHash -LiteralPath $music).Hash -ne $gifHash) {
        throw 'Imported assets changed bytes'
    }
    $width = Width-Of $h
    Send-Qa $h 0x0205 # WM_RBUTTONUP
    Wait-For { (Width-Of $h) -gt $width+100 } 'Right-click did not expand the panel picker'
    Wait-For { (Transfer-Qa $h 92) -eq 1 } 'Picker tiles were incomplete, clipped, or not centered in their rows'
    Send-Qa $h 0x0100 27
    Wait-For { (Width-Of $h) -eq $width } 'Escape did not collapse the panel picker'
    if ($testCenteredOpening) { Test-CenteredOpening $h }
    if ($testCustomize) { Test-CenteredNavigation $h }
    if ($testSettings) { Test-SettingsPolish $h; Test-ReleasePrompt $h }
    if ($testTransfer) { Test-FileSelection $h }
    if ($testPolish) {
        $null=Transfer-Qa $h 8
        $null=Transfer-Qa $h 19
        Wait-For {
            $filtered=Transfer-Qa $h 20
            if($filtered -eq 2) { throw 'A stale Clipboard hit remained active after filtering' }
            $filtered -eq 1
        } 'Clipboard fixture row did not render'
        Send-Qa $h 0x0100 27
        Wait-For { (Transfer-Qa $h 7) -eq 0 } 'Clipboard panel did not collapse'
        $null=Transfer-Qa $h 18
        Send-Qa $h 0x0312 10
        Wait-For { (Transfer-Qa $h 17) -eq 1 } 'Global shortcut did not open Quick Actions from auto-hide'
        Send-Qa $h 0x0100 27
        Wait-For { (Transfer-Qa $h 17) -eq 0 -and (Transfer-Qa $h 7) -eq 0 } 'Escape did not return to the collapsed notch'
        'Polish UI passed: live Shelf filter, Undo in both file panels and global-palette routing.'
    }
    Test-MusicIslands $h
    if ($proc.HasExited) { throw "QA process exited before shutdown: $($proc.ExitCode)" }
    Send-Qa $h 0x0010
    if (!$proc.WaitForExit(5000)) { throw 'QA app did not exit' }
    if ($proc.ExitCode -ne 0) { throw "QA process exited with code $($proc.ExitCode)" }
    $h = [IntPtr]::Zero
    if ($testCustomize -and ((Read-AssetPath widget0X) -ne "$expectedWidgetX" -or (Read-AssetPath widget0Y) -ne "$expectedWidgetY")) {
        throw 'Widget preset position did not persist'
    }
    if ($testCustomize) {
        $savedBytes = [IO.File]::ReadAllBytes($snippetFile)
        [IO.File]::WriteAllBytes($snippetFile,([byte[]](0xEF,0xBB,0xBF))+$savedBytes)
    }
    Move-Item -LiteralPath $png -Destination ($png+'.moved')
    Move-Item -LiteralPath $gif -Destination ($gif+'.moved')
    Add-Content -LiteralPath $ini -Value 'revealOnHover=1' -Encoding Unicode
    $proc = Start-Process $binary -PassThru
    Wait-For { [DiReleaseSmoke]::FindWindow($className,$title) -ne [IntPtr]::Zero } 'QA app did not restart'
    $h = [DiReleaseSmoke]::FindWindow($className,$title)
    if ((Read-AssetPath profile) -ne $profile -or (Read-AssetPath musicGif) -ne $music) {
        throw 'App did not retain the private assets after restart'
    }
    if (!(Test-Path -LiteralPath $profile) -or !(Test-Path -LiteralPath $music)) { throw 'Private asset missing after restart' }
    if ($testCustomize) {
        if ((Transfer-Qa $h 23) -ne 2) { throw 'Saved snippets did not reload after restart' }
        if ((Transfer-Qa $h 26) -ne 3) { throw 'Saved snippet text changed after restart' }
    }
    if ($testSettings -and ((Transfer-Qa $h 47) -ne 7 -or (Transfer-Qa $h 93) -ne 1 -or (Read-AssetPath centeredPanels) -ne '1')) { throw 'Appearance or centered preference changed on restart' }
    Wait-For { ![DiReleaseSmoke]::IsWindowVisible($h) } 'Hover reveal should start hidden'
    $foreground = [DiReleaseSmoke]::GetForegroundWindow()
    Send-Qa $h 0x802A 1
    Wait-For { [DiReleaseSmoke]::IsWindowVisible($h) } 'Hover did not reveal the QA notch'
    if ([DiReleaseSmoke]::GetForegroundWindow() -ne $foreground) { throw 'Hover took focus' }
    Send-Qa $h 0x802A 0
    Wait-For { ![DiReleaseSmoke]::IsWindowVisible($h) } 'Leaving did not hide the QA notch'
    if ($testCustomize) {
        "Release UI smoke passed: hover without focus theft, middle-click picker, Escape, snippets and widget presets with click-through guides, asset migration, no startup opt-in."
    } else {
        "Release UI smoke passed: hover without focus theft, middle-click picker, Escape, asset migration and restart, no startup opt-in."
    }
    "QA artifacts: $root"
} finally {
    if ($h -and $h -ne [IntPtr]::Zero -and $proc -and !$proc.HasExited -and [DiReleaseSmoke]::IsWindow($h)) {
        [void][DiReleaseSmoke]::PostMessage($h,0x0010,[UIntPtr]::Zero,[IntPtr]::Zero)
        [void]$proc.WaitForExit(5000)
    }
}
