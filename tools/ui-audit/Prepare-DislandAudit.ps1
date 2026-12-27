function Patch-AuditText([string]$File,[string]$Old,[string]$New) {
    $path = Join-Path $buildRoot ("src\" + $File)
    $current = [IO.File]::ReadAllText($path)
    if (!$current.Contains($Old)) { throw "This source revision is missing an audit entry point in ${File}: $Old" }
    [IO.File]::WriteAllText($path,$current.Replace($Old,$New))
}

function Prepare-AuditSource {
    foreach ($part in 'src','assets','tests','tools','VERSION','build.cmd') {
        Copy-Item -LiteralPath (Join-Path $resolvedSource $part) -Destination $buildRoot -Recurse
    }
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'DislandAuditProbe.inl') -Destination (Join-Path $buildRoot 'src')
    # Accept the two earlier distributions of this source in the isolated copy.
    $actions = Join-Path $buildRoot 'src\shell_actions.inl'
    $source = [IO.File]::ReadAllText($actions)
    $old = 'quickQuery.front()==L\x27>\x27'
    if ($source.Contains($old)) {
        [IO.File]::WriteAllText($actions,$source.Replace($old,"quickQuery.front()==L'>'"))
        Write-Host 'Applied the quick-command literal fix to the temporary source.'
    }
    $actions = Join-Path $buildRoot 'src\desktop_actions.inl'
    $source = [IO.File]::ReadAllText($actions)
    $old = 'int configuredDuration(int mode){'
    if ($source.Contains($old)) {
        [IO.File]::WriteAllText($actions,$source.Replace($old,'int configuredDuration(int mode) const {'))
        Write-Host 'Applied the timer const-correctness fix to the temporary source.'
    }
    $literal = $stateRoot.Replace('\','\\')
    Patch-AuditText 'win.hpp' 's+=L"\\DIsland";' ('s=L"' + $literal + '";')
    Patch-AuditText 'main.cpp' 'DIsland-single-instance' "DIsland-audit-$runId"
    Patch-AuditText 'main.cpp' 'DIslandMain' $mainClass
    Patch-AuditText 'main.cpp' 'signInFolder=di::startupFolder();' ('signInFolder=std::filesystem::path(L"' + $literal + '")/L"startup";')
    Patch-AuditText 'main.cpp' 'void refreshGlass(){' 'void refreshGlass(){glassPath=auditBackdrop.empty()?cfg.get(L"photo"):auditBackdrop;return;'
    Patch-AuditText 'main.cpp' 'AddClipboardFormatListener(hwnd);' 'auditSeed();'
    Patch-AuditText 'main.cpp' 'case WM_TIMER:' 'case WM_APP+78:return a->auditCommand(w,l);case WM_TIMER:'
    Patch-AuditText 'main.cpp' 'int run(){HINSTANCE' ('#include "DislandAuditProbe.inl"' + "`r`n int run(){HINSTANCE")
    Patch-AuditText 'main.cpp' 'updates.init(hwnd,cfg);' '/* Audit: no update polling. */'
    Patch-AuditText 'main.cpp' 'paletteChoice=cfg.num(L"paletteShortcut",0,0,3);registerPaletteShortcut(paletteChoice,false);' 'paletteChoice=0;registeredPalette=0;'
    Patch-AuditText 'calculator_window.inl' 'RegisterHotKey(hwnd,4,MOD_ALT|MOD_NOREPEAT,VK_RETURN)' 'false'
    Patch-AuditText 'scratchpad.inl' "RegisterHotKey(hwnd,5,MOD_ALT|MOD_NOREPEAT,'N')" 'false'
    foreach($id in 1..3) {
        Patch-AuditText 'main.cpp' "RegisterHotKey(hwnd,$id," "auditHotkey(hwnd,$id,"
    }
    Patch-AuditText 'main.cpp' '#include "DislandAuditProbe.inl"' ('static BOOL auditHotkey(HWND,int,UINT,UINT){return TRUE;}' + "`r`n" + '#include "DislandAuditProbe.inl"')
    Patch-AuditText 'main.cpp' 'void tray(bool add){' 'void tray(bool add){return; /* Audit: no system tray registration. */'
    Patch-AuditText 'main.cpp' 'const auto fullscreenMonitor=widgets.empty()?nullptr:widgetFullscreenMonitor(GetForegroundWindow());' 'const HMONITOR fullscreenMonitor=nullptr; /* Audit: keep fixture widgets visible for capture. */'
    Patch-AuditText 'main.cpp' 'const auto sampled=coverAudio.bands();' @'
auto sampled=coverAudio.bands();
   if(auditFeed)for(size_t i=0;i<sampled.size();++i)
    sampled[i]=.16f+.76f*float(std::abs(std::sin(double(i)*.37)*std::cos(clockNow()*4.)));
'@
    Patch-AuditText 'main.cpp' 'icon(c,id,label.empty()?r:rect(x+5,y,29,h),col);' 'icon(c,id,label.empty()?r:rect(x+5,y,29,h),col);if(label.empty())c.auditLabels.emplace_back(L"[icon "+std::to_wstring(id)+L"]",r);'
    Patch-AuditText 'main.cpp' 'GetSystemPowerStatus(&st)' 'auditPower(&st)'
    Patch-AuditText 'widget_faces.inl' 'GetSystemPowerStatus(&power)' 'auditPower(&power)'
    Patch-AuditText 'capture.hpp' 'static std::wstring directory(std::wstring folder={}){' ('static std::wstring directory(std::wstring folder={}){' + 'if(folder.empty())folder=L"' + $literal + '\\recordings";')
    Patch-AuditText 'capture.hpp' 'bool running()const{return process!=nullptr;}' 'bool auditRender=false;bool running()const{return auditRender||process!=nullptr;}'
    Patch-AuditText 'capture_controls.inl' 'void toggleRecording(){' @'
void toggleRecording(){
 closeRecorderMenu();recorder.auditRender=!recorder.auditRender;
 recorder.stopping=false;recorder.message=recorder.auditRender?L"Audit recording fixture":L"Ready";
 dirty=true;return;
'@
    Patch-AuditText 'desktop_actions.inl' 'EnumWindows([](HWND window,LPARAM output)->BOOL{' @'
  boostApps.push_back({nullptr,1234,FILETIME{},L"Audit sample app"});
  return;
  EnumWindows([](HWND window,LPARAM output)->BOOL{
'@
    Patch-AuditText 'desktop_actions.inl' 'void applyBoost(){' 'void applyBoost(){boostDialog=false;boostApps.clear();boostStatus=L"Audit only: no app closed";dirty=true;return;'
    Patch-AuditText 'transfer_win.hpp' 'inline bool copyClip(HWND owner,const di::ClipItem& item){' 'inline bool copyClip(HWND owner,const di::ClipItem& item){return item.bytes()>0;'
    Patch-AuditText 'render.hpp' 'Graphics& g;HWND hwnd;' 'std::vector<std::pair<std::wstring,D2D1_RECT_F>> auditLabels; Graphics& g;HWND hwnd;'
    Patch-AuditText 'render.hpp' 'void beginScene(int pw,int ph){' 'void beginScene(int pw,int ph){auditLabels.clear();'
    Patch-AuditText 'render.hpp' 'void begin(){resize();' ('void begin(){wchar_t name[128]{};GetClassNameW(hwnd,name,128);if(wcscmp(name,L"' + $mainClass + '"))auditLabels.clear();resize();')
    Patch-AuditText 'render.hpp' 'if(r.right<=r.left||r.bottom<=r.top||s.empty())return;FormatKey' 'if(r.right<=r.left||r.bottom<=r.top||s.empty())return;auditLabels.emplace_back(s,r);FormatKey'
    Patch-AuditText 'media.hpp' 'Media():worker([this](std::stop_token s){run(s);}){}' 'Media()=default;void auditState(MediaState sample){state=std::move(sample);}'
    Patch-AuditText 'media.hpp' 'void command(int n,double v=0){' @'
void auditCommand(int n,double v){
 if(n==0){state.pos=state.now();state.stamp=std::chrono::steady_clock::now();state.playing=!state.playing;}
 if(n==1||n==2||n==3){state.pos=n==3?v:n==2?19.:4.;state.stamp=std::chrono::steady_clock::now();}
 if(n==4)state.shuffle=v!=0;
 if(n==5)state.repeatMode=int(v);
}
void command(int n,double v=0){auditCommand(n,v);return;
'@
    Patch-AuditText 'weather.hpp' 'Weather():thread([this](std::stop_token s){run(s);}){}' 'Weather()=default;'
    Patch-AuditText 'weather.hpp' 'state={city,L"—",city.empty()?L"Set city in Widgets":L"Loading..."};' 'state={city,L"22\u00b0C",L"Partly cloudy (fixture)"};'
    Patch-AuditText 'controls.hpp' 'State get(){std::lock_guard g(m);return state;}' @'
 int auditDeviceMode=0;
 State get(){
  std::lock_guard g(m);auto fixture=state;
  fixture.wifi.radio=1;fixture.wifi.message=L"Fixture networks";
  Wifi active;active.name=L"Disland Audit Network";active.connected=true;active.signal=91;
  Wifi secure;secure.name=L"Disland Audit Secured";secure.secure=true;secure.signal=73;
  secure.auth=DOT11_AUTH_ALGO_RSNA_PSK;secure.cipher=DOT11_CIPHER_ALGO_CCMP;
  Wifi open;open.name=L"Disland Audit Guest";open.signal=52;
  fixture.wifi.networks={active,secure,open};
  fixture.bt.radio=1;fixture.bt.message=L"Fixture devices";
  fixture.bt.devices={{L"audit-active",L"Audit headphones",true,false,true},
                      {L"audit-new",L"Audit keyboard",false,true,false}};
  if(auditDeviceMode==1){fixture.wifiBusy=true;fixture.btBusy=true;fixture.wifi.networks.clear();fixture.bt.devices.clear();}
  if(auditDeviceMode==2){
   fixture.wifi.radio=0;fixture.bt.radio=0;fixture.wifi.message=L"Wi-Fi off";
   fixture.bt.message=L"Bluetooth off";fixture.wifi.networks.clear();fixture.bt.devices.clear();
  }
  return fixture;
 }
'@
    foreach($file in 'main.cpp','control_panels.inl','notification_side.inl') {
        $path = Join-Path $buildRoot ("src\" + $file)
        $source = [IO.File]::ReadAllText($path)
        $source = $source -creplace 'controlService\.(?:scanWifi|scanBt|pollWifiChanges)\((?:false)?\)', '((void)0)'
        [IO.File]::WriteAllText($path,$source)
    }
}
